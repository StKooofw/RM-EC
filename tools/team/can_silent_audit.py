import argparse
import csv
import hashlib
import json
import re
import sys
from pathlib import Path


PROBE_ID = 0x6A0
PEER_ID = 0x6A1
PAYLOAD_PREFIX = bytes((0x52, 0x4D, 0xEC, 0x04))
COUNTERS = ("rx_probe", "rx_peer", "rx_unexpected", "rx_bad_payload", "rx_out_of_order")
HEALTH_COUNTERS = ("rx_hardware_errors", "rx_resync_steps", "rx_budget_hits")
ACCEPTED_FILTER_CATEGORIES = (
    "accepted_probe_standard_data",
    "accepted_peer_standard_data",
)
REQUIRED_REJECTED_FILTER_CATEGORIES = (
    "rejected_nonmatching_standard_data",
    "rejected_same_id_extended_data",
    "rejected_same_id_standard_remote",
)
OPTIONAL_REJECTED_FILTER_CATEGORIES = ("rejected_same_id_extended_remote",)
FILTER_CATEGORIES = (
    *ACCEPTED_FILTER_CATEGORIES,
    *REQUIRED_REJECTED_FILTER_CATEGORIES,
    *OPTIONAL_REJECTED_FILTER_CATEGORIES,
)
REQUIRED_FILTER_CATEGORIES = (
    *ACCEPTED_FILTER_CATEGORIES,
    *REQUIRED_REJECTED_FILTER_CATEGORIES,
)
FRAME_COLUMNS = ("elapsed_us", "origin", "id_format", "frame_type", "can_id", "dlc", "data_hex")
UINT32_MAX = 0xFFFFFFFF
UINT64_MAX = 0xFFFFFFFFFFFFFFFF


def sha256_file(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def require_uint32(value, label):
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= UINT32_MAX:
        raise ValueError(f"{label} must be an unsigned 32-bit integer")
    return value


def require_uint64(value, label):
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= UINT64_MAX:
        raise ValueError(f"{label} must be an unsigned 64-bit integer")
    return value


def read_json(path, label):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        raise ValueError(f"Cannot read {label} JSON: {error}") from error


def read_capture(path, peer):
    frames = []
    try:
        with path.open("r", encoding="utf-8-sig", newline="") as stream:
            reader = csv.DictReader(stream)
            if reader.fieldnames != list(FRAME_COLUMNS):
                raise ValueError(f"capture columns must be exactly {','.join(FRAME_COLUMNS)}")
            previous_us = -1
            for row_number, row in enumerate(reader, start=2):
                if None in row or any(value is None for value in row.values()):
                    raise ValueError(f"capture row {row_number} has the wrong number of columns")
                elapsed_us = parse_decimal(row["elapsed_us"], "elapsed_us", row_number, UINT64_MAX)
                if elapsed_us < previous_us:
                    raise ValueError(f"capture timestamps go backwards at row {row_number}")
                previous_us = elapsed_us
                if row["origin"] != peer:
                    raise ValueError(f"capture row {row_number} is not from declared peer {peer!r}")
                if row["id_format"] not in ("standard", "extended"):
                    raise ValueError(f"capture row {row_number} has an invalid id_format")
                if row["frame_type"] not in ("data", "remote"):
                    raise ValueError(f"capture row {row_number} has an invalid frame_type")
                can_id = parse_can_id(row["can_id"], row_number)
                id_limit = 0x7FF if row["id_format"] == "standard" else 0x1FFFFFFF
                if can_id > id_limit:
                    raise ValueError(f"capture row {row_number} CAN ID does not fit its format")
                dlc = parse_decimal(row["dlc"], "dlc", row_number)
                if dlc > 8:
                    raise ValueError(f"capture row {row_number} DLC exceeds Classic CAN")
                data_hex = row["data_hex"]
                if not re.fullmatch(r"(?:[0-9a-fA-F]{2})*", data_hex):
                    raise ValueError(f"capture row {row_number} data_hex must contain whole bytes")
                data = bytes.fromhex(data_hex)
                if row["frame_type"] == "data" and len(data) != dlc:
                    raise ValueError(f"capture row {row_number} data length does not match DLC")
                if row["frame_type"] == "remote" and data:
                    raise ValueError(f"capture row {row_number} remote frames cannot carry data")
                frames.append(
                    {
                        "elapsed_us": elapsed_us,
                        "id_format": row["id_format"],
                        "frame_type": row["frame_type"],
                        "can_id": can_id,
                        "dlc": dlc,
                        "data": data,
                    }
                )
    except (OSError, UnicodeError, csv.Error) as error:
        raise ValueError(f"Cannot read capture CSV: {error}") from error
    return frames


def parse_decimal(value, label, row_number, maximum=UINT32_MAX):
    if not re.fullmatch(r"(?:0|[1-9][0-9]*)", value):
        raise ValueError(f"capture row {row_number} {label} must be an unsigned decimal integer")
    parsed = int(value)
    if parsed > maximum:
        raise ValueError(f"capture row {row_number} {label} exceeds its supported range")
    return parsed


def parse_can_id(value, row_number):
    if not re.fullmatch(r"(?:0[xX])?[0-9a-fA-F]{1,8}", value):
        raise ValueError(f"capture row {row_number} can_id must be hexadecimal")
    return int(value, 16)


def stable_snapshot(snapshot, label, command_number):
    if not isinstance(snapshot, dict):
        raise ValueError(f"{label} snapshot must be an object")
    required = ("snapshot", "command_number", "command", "running", "command_status", "mode", *COUNTERS,
                *HEALTH_COUNTERS, "tx_accepted", "rx_last_sequence", "can")
    for key in required:
        if key not in snapshot:
            raise ValueError(f"{label} snapshot is missing {key}")
    sequence = require_uint32(snapshot["snapshot"], f"{label}.snapshot")
    if sequence & 1:
        raise ValueError(f"{label} snapshot is being updated")
    if (snapshot["command_number"] != command_number or isinstance(snapshot["command"], bool) or
            snapshot["command"] != 1):
        raise ValueError(f"{label} snapshot does not belong to the same completed command 1")
    if snapshot["running"] is not False:
        raise ValueError(f"{label} command 1 must be complete")
    if (isinstance(snapshot["command_status"], bool) or snapshot["command_status"] != 0 or
            isinstance(snapshot["mode"], bool) or snapshot["mode"] != 0):
        raise ValueError(f"{label} must report RMEC_OK in RMEC_CAN_SILENT mode")
    require_uint32(snapshot["command_number"], f"{label}.command_number")
    for key in (*COUNTERS, *HEALTH_COUNTERS, "tx_accepted", "rx_last_sequence"):
        require_uint32(snapshot[key], f"{label}.{key}")
    diagnostics = snapshot["can"]
    if not isinstance(diagnostics, dict):
        raise ValueError(f"{label}.can diagnostics must be an object")
    for key in ("state", "generation", "rx_epoch", "rx_overrun_events"):
        if key not in diagnostics:
            raise ValueError(f"{label}.can diagnostics are missing {key}")
    if diagnostics["state"] != 2:
        raise ValueError(f"{label} CAN instance must be RMEC_CAN_RUNNING")
    for key in ("generation", "rx_epoch", "rx_overrun_events"):
        require_uint32(diagnostics[key], f"{label}.can.{key}")
    return snapshot


def counter_delta(before, after, name):
    return (after[name] - before[name]) & UINT32_MAX


def audit(capture_path, report_path, original_path, source_declaration, peer):
    if not source_declaration.strip():
        raise ValueError("source declaration must not be empty")
    capture = read_capture(capture_path, peer)
    report = read_json(report_path, "board report")
    if not isinstance(report, dict) or report.get("schema") != "rmec-can-silent-report-window/v1":
        raise ValueError("board report schema must be rmec-can-silent-report-window/v1")
    window = report.get("window")
    if not isinstance(window, dict):
        raise ValueError("board report must include a capture window")
    start_us = require_uint64(window.get("start_us"), "window.start_us")
    end_us = require_uint64(window.get("end_us"), "window.end_us")
    if end_us <= start_us:
        raise ValueError("capture window must have positive duration")
    if not capture:
        raise ValueError("capture must contain at least one observed peer frame")
    if any(frame["elapsed_us"] < start_us or frame["elapsed_us"] > end_us for frame in capture):
        raise ValueError("capture frame lies outside the declared observation window")
    before = report.get("before")
    after = report.get("after")
    if not isinstance(before, dict) or not isinstance(after, dict):
        raise ValueError("board report must include before and after snapshots")
    command_number = require_uint32(before.get("command_number"), "before.command_number")
    stable_snapshot(before, "before", command_number)
    stable_snapshot(after, "after", command_number)
    valid_frames_before = (
        before["rx_probe"] + before["rx_peer"] - before["rx_bad_payload"]
    ) & UINT32_MAX
    if valid_frames_before or before["rx_out_of_order"]:
        raise ValueError(
            "before snapshot must be from command 1 before its first valid RX frame"
        )
    snapshot_advance = (after["snapshot"] - before["snapshot"]) & UINT32_MAX
    if snapshot_advance == 0 or snapshot_advance >= 0x80000000 or snapshot_advance & 1:
        raise ValueError("after snapshot must be a newer stable report publication")
    expected = {name: 0 for name in COUNTERS}
    categories = {name: 0 for name in FILTER_CATEGORIES}
    other_rejected = {"extended": 0, "remote": 0}
    valid_sequences = []
    for frame in capture:
        is_selected_format = frame["id_format"] == "standard" and frame["frame_type"] == "data"
        if is_selected_format and frame["can_id"] == PROBE_ID:
            category = "accepted_probe_standard_data"
        elif is_selected_format and frame["can_id"] == PEER_ID:
            category = "accepted_peer_standard_data"
        elif (frame["can_id"] in (PROBE_ID, PEER_ID) and
              frame["id_format"] == "extended" and frame["frame_type"] == "data"):
            category = "rejected_same_id_extended_data"
        elif (frame["can_id"] in (PROBE_ID, PEER_ID) and
              frame["id_format"] == "standard" and frame["frame_type"] == "remote"):
            category = "rejected_same_id_standard_remote"
        elif (frame["can_id"] in (PROBE_ID, PEER_ID) and
              frame["id_format"] == "extended" and frame["frame_type"] == "remote"):
            category = "rejected_same_id_extended_remote"
        elif is_selected_format:
            category = "rejected_nonmatching_standard_data"
        else:
            other_rejected[frame["id_format"] if frame["id_format"] == "extended" else "remote"] += 1
            continue
        categories[category] += 1
        if category not in ("accepted_probe_standard_data", "accepted_peer_standard_data"):
            continue
        expected["rx_probe" if frame["can_id"] == PROBE_ID else "rx_peer"] += 1
        payload = frame["data"]
        if len(payload) != 8 or payload[:4] != PAYLOAD_PREFIX:
            expected["rx_bad_payload"] += 1
            continue
        valid_sequences.append(int.from_bytes(payload[4:], "little"))
    for previous, current in zip(valid_sequences, valid_sequences[1:]):
        if current != (previous + 1) & UINT32_MAX:
            expected["rx_out_of_order"] += 1

    observed = {name: counter_delta(before, after, name) for name in COUNTERS}
    mismatches = {
        name: {"expected": expected[name], "observed": observed[name]}
        for name in COUNTERS
        if expected[name] != observed[name]
    }
    accepted_tx = counter_delta(before, after, "tx_accepted")
    if accepted_tx:
        mismatches["tx_accepted"] = {"expected": 0, "observed": accepted_tx}
    health = {
        name: counter_delta(before, after, name)
        for name in HEALTH_COUNTERS
    }
    health["rx_overrun_events"] = counter_delta(
        before["can"], after["can"], "rx_overrun_events"
    )
    for key in ("generation", "rx_epoch"):
        if before["can"][key] != after["can"][key]:
            health[f"{key}_changed"] = {
                "before": before["can"][key],
                "after": after["can"][key],
            }
    health_mismatches = {
        name: value for name, value in health.items()
        if value != 0
    }
    missing_filter_categories = [
        name for name in REQUIRED_FILTER_CATEGORIES if categories[name] == 0
    ]
    complete_filter_coverage = not missing_filter_categories
    if valid_sequences and after["rx_last_sequence"] != valid_sequences[-1]:
        mismatches["rx_last_sequence"] = {
            "expected": valid_sequences[-1],
            "observed": after["rx_last_sequence"],
        }
    aggregate_counters_match = not mismatches and not health_mismatches
    return {
        "schema": "rmec-can-silent-audit-result/v1",
        "passed": aggregate_counters_match and complete_filter_coverage,
        "aggregate_counters_match": aggregate_counters_match,
        "complete_filter_coverage": complete_filter_coverage,
        "missing_filter_categories": missing_filter_categories,
        "claim": "command 1 silent-mode aggregate RX reconciliation and required filter-category coverage",
        "source_declaration": source_declaration,
        "peer": peer,
        "inputs": {
            "original_capture": {"path": str(original_path), "sha256": sha256_file(original_path)},
            "capture_csv": {"path": str(capture_path), "sha256": sha256_file(capture_path)},
            "board_report": {"path": str(report_path), "sha256": sha256_file(report_path)},
        },
        "command_number": command_number,
        "window_us": {"start": start_us, "end": end_us},
        "window_duration_us": end_us - start_us,
        "capture_frames": len(capture),
        "filter_category_frames": categories,
        "other_rejected_frames": other_rejected,
        "frames_expected_to_be_filtered": sum(
            categories[name] for name in FILTER_CATEGORIES
            if name not in ACCEPTED_FILTER_CATEGORIES
        ) +
            sum(other_rejected.values()),
        "valid_probe_sequences": len(valid_sequences),
        "expected": expected,
        "observed": observed,
        "health_error_deltas": health,
        "mismatches": mismatches,
        "health_errors": health_mismatches,
        "limits": [
            "This compares software counters with peer-transmitted frame records only.",
            "It does not establish ACK-slot state, controller acceptance of every individual frame, physical errors, peer application behavior, or bus-off.",
        ],
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description="Reconcile a Classic CAN peer capture with command 1 silent-mode counters.")
    parser.add_argument("--capture", required=True, type=Path, help="Canonical UTF-8 CSV capture")
    parser.add_argument("--report", required=True, type=Path, help="Before/after debugger report JSON")
    parser.add_argument("--original", required=True, type=Path, help="Original raw capture whose hash is retained")
    parser.add_argument("--source-declaration", required=True, help="Capture source, device, and export provenance")
    parser.add_argument("--peer", required=True, help="Peer name used in the capture origin column")
    parser.add_argument("--output", type=Path, help="Write the audit result JSON to this path")
    args = parser.parse_args(argv)
    try:
        inputs = (args.capture.resolve(), args.report.resolve(), args.original.resolve())
        if args.output and args.output.resolve() in inputs:
            raise ValueError("output path must not replace an input evidence file")
        result = audit(args.capture, args.report, args.original, args.source_declaration, args.peer)
        output = json.dumps(result, indent=2) + "\n"
        if args.output:
            args.output.write_text(output, encoding="utf-8")
        else:
            sys.stdout.write(output)
        return 0 if result["passed"] else 1
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    raise SystemExit(main())
