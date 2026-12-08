"""Compare a clean UART byte window with two RA-03g snapshots. Offline only."""

import argparse
import hashlib
import json
import struct
import sys
from fractions import Fraction
from pathlib import Path

from replay import byte_hash, crc

MASK = 0xFFFFFFFF
RUNNING = 2  # RMEC_UART_ASYNC_RUNNING
FAULTED = 3  # RMEC_UART_ASYNC_FAULTED
COUNTERS = ("data_bytes", "gap_events", "rx_gaps", "rx_known_dropped", "rx_unknown_loss_events")
FRAME_COUNTERS = ("referee_state_frames", "referee_power_frames")
PARSER_REJECTED = "referee_parser_rejected"
THROUGHPUT_BAUD = {"referee-115200": 115200, "mc02-referee-921600": 921600}
MC02_THROUGHPUT_FRAMES = 251345


def u32(record, field):
    value = record[field]
    if type(value) is not int or not 0 <= value <= MASK:
        raise ValueError(f"{field}: expected an unsigned 32-bit JSON integer")
    return value


def read_snapshot(raw, protocol, *, require_trial=False):
    record = json.loads(raw)
    window = record["window"]
    if not isinstance(window, str) or not window.strip():
        raise ValueError("window: expected a nonempty capture identifier")
    sequence = u32(record, "sequence_before")
    if sequence & 1 or sequence != u32(record, "sequence_after"):
        raise ValueError("snapshot sequence changed during read or was odd")
    capture = record["capture"]
    polls = u32(capture, "polls")
    if sequence != ((2 * polls) & MASK):
        raise ValueError("snapshot sequence does not match the published poll count")
    port = capture[protocol]
    status = port["status"]
    fields = {
        "window": window,
        "sequence": sequence,
        "polls": polls,
        "sampled_ms": u32(capture, "sampled_ms"),
    }
    if require_trial:
        trial_id = record["trial_id"]
        if not isinstance(trial_id, str) or not trial_id.strip():
            raise ValueError("trial_id: expected a nonempty trial identifier")
        fields["trial_id"] = trial_id
    for field in ("data_bytes", "byte_hash", "gap_events"):
        fields[field] = u32(port, field)
    for field in (*COUNTERS[2:], "state", "run_generation", "rx_generation"):
        fields[field] = u32(status, field)
    if protocol == "referee":
        for field in (*FRAME_COUNTERS, PARSER_REJECTED):
            fields[field] = u32(capture, field)
    return fields


def referee_counts(data):
    """Count the two commands accepted by rmec_referee.c in an aligned byte export."""
    counts = dict.fromkeys(FRAME_COUNTERS, 0)
    offset = 0
    while offset < len(data):
        header = data[offset:offset + 5]
        if len(header) < 5:
            raise ValueError(f"truncated referee header at byte {offset}")
        size = int.from_bytes(header[1:3], "little")
        if header[0] != 0xA5 or size > 128 or crc(header[:4], 0xFF, 0x8C) != header[4]:
            raise ValueError(f"invalid referee header at byte {offset}")
        end = offset + size + 9
        if end > len(data):
            raise ValueError(f"truncated referee frame at byte {offset}")
        frame = data[offset:end]
        if crc(frame[:-2], 0xFFFF, 0x8408) != int.from_bytes(frame[-2:], "little"):
            raise ValueError(f"invalid referee frame CRC at byte {offset}")
        command = int.from_bytes(frame[5:7], "little")
        if command == 0x0201 and size == 13:
            counts["referee_state_frames"] += 1
        if command == 0x0202 and size == 16:
            power = struct.unpack_from("<f", frame, 11)[0]
            if not 0 <= power <= 2000:
                raise ValueError(f"invalid referee power at byte {offset}")
            counts["referee_power_frames"] += 1
        offset = end
    return counts


def reconcile(protocol, data, start, end):
    if not 0 < len(data) <= MASK:
        raise ValueError("raw window must contain 1 to 4294967295 bytes")
    if start["window"] != end["window"]:
        raise ValueError("snapshots must identify the same capture window")
    polls = (end["polls"] - start["polls"]) & MASK
    if not 0 < polls < (1 << 31):
        raise ValueError("snapshot polls did not advance or the pair is out of order")
    if start["run_generation"] != end["run_generation"]:
        raise ValueError("UART run generation changed. Loss counters can reset across runs")

    expected = dict.fromkeys(COUNTERS, 0)
    expected["data_bytes"] = len(data)
    if protocol == "referee":
        expected.update(referee_counts(data))
        expected[PARSER_REJECTED] = 0
    observed = {field: (end[field] - start[field]) & MASK for field in expected}
    expected["fnv1a32"] = byte_hash(data, start["byte_hash"])
    observed["fnv1a32"] = f"0x{end['byte_hash']:08x}"
    mismatches = [field for field in expected if expected[field] != observed[field]]
    if start["state"] != RUNNING or end["state"] != RUNNING:
        mismatches.append("UART state")
    if start["rx_generation"] != end["rx_generation"]:
        mismatches.append("RX generation")
    return {
        "result": "FAIL" if mismatches else "PASS",
        "expected": expected,
        "observed": observed,
        "mismatches": mismatches,
        "poll_delta": polls,
        "snapshots": {"start": start, "end": end},
    }


def recovery(before, byte_report):
    start, end = (byte_report["snapshots"][side] for side in ("start", "end"))
    if any(before[key] != start[key] or start[key] != end[key] for key in ("trial_id", "window")):
        raise ValueError("recovery snapshots must identify the same trial and window")
    for earlier, later in ((before, start), (start, end)):
        if any(not 0 < ((later[key] - earlier[key]) & MASK) < (1 << 31) for key in ("polls", "sampled_ms")):
            raise ValueError("recovery snapshot polls and sample time must advance")

    run_delta = (start["run_generation"] - before["run_generation"]) & MASK
    rx_delta = (start["rx_generation"] - before["rx_generation"]) & MASK
    if run_delta >= (1 << 31) or rx_delta >= (1 << 31):
        raise ValueError("UART generations are out of order")
    failures = []
    gaps = None
    if run_delta:
        transition = "fault-restart"
        if before["state"] != FAULTED:
            failures.append("restart requires a prior FAULTED snapshot")
        if rx_delta < run_delta:
            failures.append("RX generation must advance at least once per UART restart")
        # Driver loss counters are reset by deinit. Do not subtract across runs.
    else:
        transition = "same-run-gap"
        gaps = {key: (start[key] - before[key]) & MASK for key in COUNTERS[1:]}
        if before["state"] != RUNNING or not (0 < gaps["gap_events"] <= gaps["rx_gaps"] == rx_delta):
            failures.append("same-run recovery requires an observed GAP and matching RX generation advance")
        if gaps["rx_unknown_loss_events"] > gaps["rx_gaps"]:
            failures.append("unknown loss events exceed the number of driver GAPs")
        if gaps["rx_known_dropped"] >= (1 << 31):
            failures.append("known dropped byte count is out of order or exceeds the recovery window range")
    if byte_report["result"] != "PASS":
        failures.append("post-recovery bytes did not reconcile in a stable RUNNING window")
    return {
        "transition": transition, "run_generation_delta": run_delta, "rx_generation_delta": rx_delta,
        "loss_deltas": gaps, "before": before, "failures": failures,
        "calculation_result": "FAIL" if failures else "PASS",
    }


def throughput(profile, timing, inputs, byte_report, data):
    nominal = THROUGHPUT_BAUD[profile]
    board = timing["board"]
    if board not in ("board_c", "dmmc02") or (nominal == 921600 and board != "dmmc02"):
        raise ValueError(f"{profile}: unsupported board in timing record")
    start, end_snapshot = (byte_report["snapshots"][side] for side in ("start", "end"))
    if timing["window"] != start["window"]:
        raise ValueError("timing record and snapshots must identify the same capture window")
    if timing["trial_id"] != start["trial_id"] or end_snapshot["trial_id"] != timing["trial_id"]:
        raise ValueError("timing record and snapshots must identify the same trial")
    board_ms = (end_snapshot["sampled_ms"] - start["sampled_ms"]) & MASK
    if not 0 < board_ms < (1 << 31):
        raise ValueError("board sample time did not advance or the pair is out of order")
    for key, source in (("decoded_sha256", "raw"), ("capture_sha256", "line_samples"),
                        ("start_snapshot_sha256", "start"), ("end_snapshot_sha256", "end")):
        if timing[key] != inputs[source]["sha256"]:
            raise ValueError(f"{key}: does not match the supplied input")

    values = {}
    for field in ("sample_rate_hz", "first_start_sample", "last_stop_end_sample",
                  "baud_start_sample", "baud_end_sample", "baud_bits"):
        value = timing[field]
        if type(value) is not int or not 0 <= value < (1 << 63):
            raise ValueError(f"{field}: expected a nonnegative sample index or count")
        values[field] = value
    rate = values["sample_rate_hz"]
    bits = values["baud_bits"]
    first, end = values["first_start_sample"], values["last_stop_end_sample"]
    baud_start, baud_end = values["baud_start_sample"], values["baud_end_sample"]
    if not (rate > 0 and bits > 0 and first <= baud_start < baud_end <= end):
        raise ValueError("invalid sample rate, bit count or timing interval")
    duration = Fraction(end - first, rate)
    baud = Fraction(bits * rate, baud_end - baud_start)
    decoded_bytes = byte_report["expected"]["data_bytes"]
    bytes_per_second = decoded_bytes / duration
    # Two percent is the field plan's line-rate tolerance. Apply its lower
    # bound to effective throughput as well, so a gapped replay cannot pass.
    lower = Fraction(nominal * 98, 100)
    upper = Fraction(nominal * 102, 100)
    failures = []
    if not lower <= baud <= upper:
        failures.append("measured baud outside tolerance")
    if not lower <= 10 * bytes_per_second <= upper:
        failures.append("effective 8N1 throughput outside tolerance")
    # The snapshots enclose the line capture. Allow two percent relative
    # clock tolerance plus two ticks for the millisecond endpoints.
    if board_ms + 2 < 980 * duration:
        failures.append("board snapshots do not cover the line activity interval")
    if nominal == 115200 and (duration < 60 or decoded_bytes < 691200):
        failures.append("115200 workload shorter than 60 s or smaller than 691200 bytes")
    if nominal == 921600 and (
        decoded_bytes != MC02_THROUGHPUT_FRAMES * 22
        or byte_report["expected"]["referee_state_frames"] != MC02_THROUGHPUT_FRAMES
    ):
        failures.append("921600 workload must contain 251345 state frames of 22 bytes")
    elif nominal == 921600 and any(sequence != index % 256 for index, sequence in enumerate(data[3::22])):
        failures.append("921600 state frames must follow the replay sequence from zero")
    if byte_report["result"] != "PASS":
        failures.append("stable byte and frame reconciliation failed")
    return {
        "profile": profile,
        "board": board,
        "trial_id": timing["trial_id"],
        "window": timing["window"],
        "calculation_result": "FAIL" if failures else "PASS",
        "failures": failures,
        "timing": values,
        "nominal_baud": nominal,
        "measured_baud": float(baud),
        "activity_seconds": float(duration),
        "board_window_ms": board_ms,
        "bytes_per_second": float(bytes_per_second),
        "full_line_bytes_per_second": nominal / 10,
        "deviation_percent": float(100 * (10 * bytes_per_second / nominal - 1)),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("protocol", choices=("dbus", "referee"))
    parser.add_argument("raw", type=Path)
    parser.add_argument("start", type=Path)
    parser.add_argument("end", type=Path)
    parser.add_argument("--source", required=True, choices=("line-capture", "synthetic-replay"))
    parser.add_argument("--throughput", choices=THROUGHPUT_BAUD,
                        help="apply the selected sustained referee RX criteria")
    parser.add_argument("--recovery-from", type=Path, help="snapshot before a GAP or during a UART fault")
    parser.add_argument("--line-timing", type=Path, help="sample-index timing record for the same capture")
    parser.add_argument("--line-samples", type=Path, help="original analyzer capture for this trial")
    args = parser.parse_args()
    if args.throughput and args.recovery_from:
        parser.error("--throughput and --recovery-from are mutually exclusive")
    if args.throughput:
        if args.protocol != "referee" or args.source != "line-capture" or not (args.line_timing and args.line_samples):
            parser.error("--throughput requires referee line-capture, --line-timing and --line-samples")
    elif args.recovery_from:
        if args.source != "line-capture" or not args.line_samples or args.line_timing:
            parser.error("--recovery-from requires line-capture and --line-samples")
    elif args.line_timing or args.line_samples:
        parser.error("--line-timing and --line-samples require an evidence mode")
    report = {"protocol": args.protocol, "source": args.source, "inputs": {}}
    inputs = {}
    try:
        extra = ("line_timing",) if args.throughput else ("recovery_from",) if args.recovery_from else ()
        for name in ("raw", "start", "end", *extra):
            path = getattr(args, name)
            report["inputs"][name] = {"path": str(path)}
            inputs[name] = path.read_bytes()
            report["inputs"][name].update(
                bytes=len(inputs[name]), sha256=hashlib.sha256(inputs[name]).hexdigest()
            )
        require_trial = bool(extra)
        start = read_snapshot(inputs["start"], args.protocol, require_trial=require_trial)
        end = read_snapshot(inputs["end"], args.protocol, require_trial=require_trial)
        report.update(reconcile(args.protocol, inputs["raw"], start, end))
        if require_trial:
            digest = hashlib.sha256()
            size = 0
            with args.line_samples.open("rb") as stream:
                for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                    size += len(chunk)
                    digest.update(chunk)
            if not size:
                raise ValueError("original analyzer capture is empty")
            capture_sha256 = digest.hexdigest()
            if any(capture_sha256 == artifact["sha256"] for artifact in report["inputs"].values()):
                raise ValueError("original analyzer capture must be separate from the evidence inputs")
            report["inputs"]["line_samples"] = {
                "path": str(args.line_samples), "bytes": size, "sha256": capture_sha256,
            }
            report["byte_result"] = report["result"]
            if args.throughput:
                check = throughput(args.throughput, json.loads(inputs["line_timing"]), report["inputs"],
                                   report, inputs["raw"])
                report["throughput"] = check
                extra_artifacts = ()
            else:
                before = read_snapshot(inputs["recovery_from"], args.protocol, require_trial=True)
                check = recovery(before, report)
                report["recovery"] = check
                extra_artifacts = ("recovery_from",)
            report["evidence_binding"] = {
                "status": "PENDING_INDEPENDENT_REVIEW",
                "trial_id": start["trial_id"],
                "window": start["window"],
                "artifacts": {
                    key: report["inputs"][key]["sha256"]
                    for key in ("line_samples", "raw", "start", "end", *extra_artifacts)
                },
                "review_required": (
                    "Manually supplied IDs and matching hashes do not prove one physical run. "
                    "An independent reviewer must verify the original waveform, decoded export, "
                    "and all firmware snapshots belong to this same acquisition window."
                ),
            }
            report["result"] = "HARDWARE_VERIFICATION_PENDING" if check["calculation_result"] == "PASS" else "FAIL"
    except (OSError, ValueError, KeyError, TypeError) as error:
        report.update(result="INVALID", error=str(error))
    print(json.dumps(report, indent=2, ensure_ascii=True))
    return {"PASS": 0, "FAIL": 1, "INVALID": 2, "HARDWARE_VERIFICATION_PENDING": 3}[report["result"]]


if __name__ == "__main__":
    sys.exit(main())
