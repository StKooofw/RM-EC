"""Compare a clean UART byte window with two RA-03g snapshots. Offline only."""

import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

from replay import byte_hash, crc

MASK = 0xFFFFFFFF
RUNNING = 2  # RMEC_UART_ASYNC_RUNNING
COUNTERS = ("data_bytes", "gap_events", "rx_gaps", "rx_known_dropped", "rx_unknown_loss_events")
FRAME_COUNTERS = ("referee_state_frames", "referee_power_frames")
PARSER_REJECTED = "referee_parser_rejected"


def u32(record, field):
    value = record[field]
    if type(value) is not int or not 0 <= value <= MASK:
        raise ValueError(f"{field}: expected an unsigned 32-bit JSON integer")
    return value


def read_snapshot(raw, protocol):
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("protocol", choices=("dbus", "referee"))
    parser.add_argument("raw", type=Path)
    parser.add_argument("start", type=Path)
    parser.add_argument("end", type=Path)
    parser.add_argument("--source", required=True, choices=("line-capture", "synthetic-replay"))
    args = parser.parse_args()
    report = {"protocol": args.protocol, "source": args.source, "inputs": {}}
    inputs = {}
    try:
        for name in ("raw", "start", "end"):
            path = getattr(args, name)
            report["inputs"][name] = {"path": str(path)}
            inputs[name] = path.read_bytes()
            report["inputs"][name].update(
                bytes=len(inputs[name]), sha256=hashlib.sha256(inputs[name]).hexdigest()
            )
        start = read_snapshot(inputs["start"], args.protocol)
        end = read_snapshot(inputs["end"], args.protocol)
        report.update(reconcile(args.protocol, inputs["raw"], start, end))
    except (OSError, ValueError, KeyError, TypeError) as error:
        report.update(result="INVALID", error=str(error))
    print(json.dumps(report, indent=2, ensure_ascii=True))
    return {"PASS": 0, "FAIL": 1, "INVALID": 2}[report["result"]]


if __name__ == "__main__":
    sys.exit(main())
