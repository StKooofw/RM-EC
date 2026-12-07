"""Reconcile one physical Classic CAN TX, its ACK slot, peer RX and board ticket."""

import argparse
import csv
import hashlib
import json
import re
import sys
from pathlib import Path

UINT32_MAX = 0xFFFFFFFF
TX_ID = 0x6A0
PAYLOAD_PREFIX = bytes((0x52, 0x4D, 0xEC, 0x04))
ATTEMPT_COLUMNS = ("attempt", "elapsed_us", "can_id", "id_format", "frame_type", "dlc", "data_hex", "ack_slot")
PEER_COLUMNS = ("elapsed_us", "origin", "can_id", "id_format", "frame_type", "dlc", "data_hex")


def sha256_file(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def uint(value, label, maximum=UINT32_MAX):
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= maximum:
        raise ValueError(f"{label} must be an unsigned integer no greater than {maximum}")
    return value


def read_capture(path, columns, label, allow_empty=False, expected_origin=None):
    try:
        with path.open("r", encoding="utf-8-sig", newline="") as stream:
            reader = csv.DictReader(stream)
            if reader.fieldnames != list(columns):
                raise ValueError(f"{label} columns must be exactly {','.join(columns)}")
            rows = []
            previous = -1
            for number, row in enumerate(reader, start=2):
                if None in row or any(item is None for item in row.values()):
                    raise ValueError(f"{label} row {number} has the wrong number of columns")
                stamp_text = row["elapsed_us"]
                if not re.fullmatch(r"(?:0|[1-9][0-9]*)", stamp_text):
                    raise ValueError(f"{label} row {number} elapsed_us must be unsigned decimal")
                stamp = int(stamp_text)
                if stamp > 0xFFFFFFFFFFFFFFFF or stamp < previous:
                    raise ValueError(f"{label} row {number} timestamp is invalid or goes backwards")
                previous = stamp
                if expected_origin is not None and row["origin"] != expected_origin:
                    raise ValueError(f"{label} row {number} is not from declared peer {expected_origin!r}")
                can_id = row["can_id"]
                if not re.fullmatch(r"0x(?:0|[1-9a-fA-F][0-9a-fA-F]*)", can_id):
                    raise ValueError(f"{label} row {number} CAN ID must be hexadecimal")
                fmt = row["id_format"]
                frame_type = row["frame_type"]
                dlc_text = row["dlc"]
                data_hex = row["data_hex"]
                if fmt != "standard" or frame_type != "data":
                    raise ValueError(f"{label} row {number} must describe a standard data frame")
                if not re.fullmatch(r"(?:0|[1-8])", dlc_text):
                    raise ValueError(f"{label} row {number} DLC is invalid")
                if not re.fullmatch(r"(?:[0-9a-fA-F]{2})*", data_hex):
                    raise ValueError(f"{label} row {number} data_hex must contain whole bytes")
                data = bytes.fromhex(data_hex)
                if len(data) != int(dlc_text):
                    raise ValueError(f"{label} row {number} data length does not match DLC")
                item = {"elapsed_us": stamp, "can_id": int(can_id, 16),
                        "id_format": fmt, "frame_type": frame_type,
                        "dlc": int(dlc_text), "data": data}
                if "attempt" in row:
                    attempt_text = row["attempt"]
                    if not re.fullmatch(r"[1-9][0-9]*", attempt_text):
                        raise ValueError(f"{label} row {number} attempt must start at one")
                    item["attempt"] = int(attempt_text)
                    if item["attempt"] != len(rows) + 1:
                        raise ValueError(f"{label} row {number} attempt numbers must be consecutive")
                    if row["ack_slot"] not in ("dominant", "recessive"):
                        raise ValueError(f"{label} row {number} ACK slot must be dominant or recessive")
                    item["ack_slot"] = row["ack_slot"]
                if "ack_us" in row:
                    ack = row["ack_us"]
                    if not re.fullmatch(r"(?:0|[1-9][0-9]*)", ack) or not stamp < int(ack) <= 0xFFFFFFFFFFFFFFFF:
                        raise ValueError(f"{label} row {number} ACK slot must follow the frame start")
                    item["ack_us"] = int(ack)
                rows.append(item)
    except (OSError, UnicodeError, csv.Error) as error:
        raise ValueError(f"Cannot read {label} CSV: {error}") from error
    if not rows and not allow_empty:
        raise ValueError(f"{label} must contain at least one frame")
    return rows


def stable_snapshot(snapshot, label):
    if not isinstance(snapshot, dict):
        raise ValueError(f"{label} must be a JSON object")
    sequence = uint(snapshot.get("snapshot"), f"{label}.snapshot")
    if sequence & 1:
        raise ValueError(f"{label} snapshot is being updated")
    return snapshot


def read_board_report(path):
    try:
        report = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        raise ValueError(f"Cannot read board report JSON: {error}") from error
    if not isinstance(report, dict) or report.get("schema") != "rmec-can-active-tx-report/v1":
        raise ValueError("board report schema must be rmec-can-active-tx-report/v1")
    window = report.get("window")
    if not isinstance(window, dict):
        raise ValueError("board report must contain an analyzer capture window")
    start = uint(window.get("start_us"), "window.start_us", 0xFFFFFFFFFFFFFFFF)
    end = uint(window.get("end_us"), "window.end_us", 0xFFFFFFFFFFFFFFFF)
    if end <= start:
        raise ValueError("capture window must have positive duration")
    before = stable_snapshot(report.get("before"), "before")
    after = stable_snapshot(report.get("after"), "after")
    number = uint(after.get("command_number"), "after.command_number")
    if number == 0:
        raise ValueError("after command number must be positive")
    if uint(after.get("command"), "after.command") != 3 or after.get("running") is not False:
        raise ValueError("after snapshot must be one completed command 3")
    if uint(after.get("command_status"), "after.command_status") != 0:
        raise ValueError("command 3 must report RMEC_OK")
    if (uint(before.get("command_number"), "before.command_number") != number
            or uint(before.get("command"), "before.command") != 3
            or before.get("running") is not False):
        raise ValueError("before and after must be stable snapshots of the same completed command 3")
    if uint(after.get("mode"), "after.mode") != 0:
        raise ValueError("command 3 must restore RMEC_CAN_SILENT after the active probe")
    snapshot_delta = (after["snapshot"] - before["snapshot"]) & UINT32_MAX
    if snapshot_delta == 0 or snapshot_delta >= 0x80000000 or snapshot_delta & 1:
        raise ValueError("board report snapshot must advance between stable reads")
    return report, (start, end), uint(after.get("tx_sequence_base"), "after.tx_sequence_base")


def validate_frame(frame, label, expected_sequence):
    if frame["can_id"] != TX_ID or frame["dlc"] != 8:
        raise ValueError(f"{label} must be one standard 0x6a0 DLC-8 frame")
    data = frame["data"]
    if data[:4] != PAYLOAD_PREFIX:
        raise ValueError(f"{label} has an invalid 0x524d ec04 payload prefix")
    sequence = int.from_bytes(data[4:], "little")
    if sequence != expected_sequence:
        raise ValueError(f"{label} sequence does not match the board report")
    return sequence


def audit(analyzer_path, peer_path, board_path, raw_analyzer_path, raw_peer_path,
          analyzer_source, peer_name, mode):
    if not analyzer_source.strip() or not peer_name.strip():
        raise ValueError("analyzer source and peer name declarations must not be empty")
    inputs = (analyzer_path, peer_path, board_path, raw_analyzer_path, raw_peer_path)
    for index, path in enumerate(inputs):
        if any(path.samefile(other) for other in inputs[:index]):
            raise ValueError("each evidence input must be a separate file")
    attempts = read_capture(analyzer_path, ATTEMPT_COLUMNS, "analyzer attempts")
    peer_frames = read_capture(peer_path, PEER_COLUMNS, "peer receive log",
                               allow_empty=True, expected_origin=peer_name)
    report, (start, end), expected_sequence = read_board_report(board_path)
    for label, original in (("analyzer", raw_analyzer_path), ("peer", raw_peer_path)):
        if not original.is_file() or original.stat().st_size == 0:
            raise ValueError(f"{label} original raw capture must be preserved and nonempty")

    outside = [frame for frame in (*attempts, *peer_frames)
               if not start <= frame["elapsed_us"] <= end]
    if outside:
        raise ValueError("frame record lies outside the analyzer capture window")
    analyzer_frames = []
    for item in attempts:
        validate_frame(item, "analyzer attempt", expected_sequence)
        analyzer_frames.append(item["data"])
    if len(set(analyzer_frames)) != 1:
        raise ValueError("CAN retransmission attempts must retain one identical trial frame")
    dominant = sum(item["ack_slot"] == "dominant" for item in attempts)
    recessive = len(attempts) - dominant
    observed_rx = [validate_frame(item, "peer receive", expected_sequence) for item in peer_frames]

    terminal = report["after"].get("last_tx")
    ticket = report["after"].get("tx_last_ticket")
    if not isinstance(terminal, dict) or not isinstance(ticket, dict):
        raise ValueError("board report must include last_tx and tx_last_ticket")
    required_counts = ("tx_accepted", "tx_terminal", "tx_enqueued", "tx_controller_terminal",
                       "tx_sent", "tx_ack", "tx_failed", "tx_unconfirmed", "tx_cancelled", "tx_fault")
    for name in required_counts:
        uint(report["after"].get(name), f"after.{name}")
    if report["after"]["tx_errors"]:
        raise ValueError("board report contains TX ticket or terminal errors")
    if report["after"]["tx_accepted"] != 1 or report["after"]["tx_terminal"] != 1:
        raise ValueError("command 3 must accept and terminate exactly one application request")
    if (report["after"]["tx_enqueued"] != 1 or report["after"]["tx_controller_terminal"] != 1
            or uint(report["after"].get("tx_sequence_base"), "after.tx_sequence_base") != expected_sequence
            or uint(report["after"].get("tx_last_sequence"), "after.tx_last_sequence") != expected_sequence):
        raise ValueError("board terminal and one-shot sequence must match the accepted request")
    if (not isinstance(ticket, dict)
            or uint(ticket.get("generation"), "tx_last_ticket.generation") != uint(
                report["after"].get("start_generation"), "after.start_generation")
            or uint(ticket.get("request"), "tx_last_ticket.request") == 0
            or terminal.get("ticket") != ticket
            or terminal.get("controller_enqueued") is not True
            or terminal.get("controller_terminal") is not True):
        raise ValueError("controller terminal must match the accepted request ticket and active generation")
    outcome = uint(terminal.get("outcome"), "last_tx.outcome", 4)
    stop_reason = uint(terminal.get("stop_reason"), "last_tx.stop_reason", 4)
    can = report["after"].get("can")
    if (not isinstance(can, dict) or uint(can.get("state"), "after.can.state") != 2
            or uint(can.get("last_fault"), "after.can.last_fault") != 0):
        raise ValueError("command 3 must restore a healthy running CAN instance")
    failures = []
    if mode == "ack":
        if (outcome != 0 or stop_reason != 0 or terminal.get("link_ack") is not True
                or report["after"]["tx_enqueued"] != 1
                or report["after"]["tx_controller_terminal"] != 1
                or report["after"]["tx_sent"] != 1 or report["after"]["tx_ack"] != 1
                or any(report["after"][name] for name in ("tx_failed", "tx_unconfirmed", "tx_cancelled", "tx_fault"))):
            failures.append("board controller terminal does not confirm the active-mode ACK")
        if dominant != 1:
            failures.append("exactly one transmitted attempt must receive a dominant ACK slot")
        elif attempts[-1]["ack_slot"] != "dominant":
            failures.append("a retransmission appears after the acknowledged attempt")
        if len(observed_rx) != 1:
            failures.append("named peer must receive exactly one matching frame")
        elif peer_frames[0]["elapsed_us"] < attempts[0]["elapsed_us"]:
            failures.append("peer receive precedes the first transmit attempt")
        elif (dominant == 1 and attempts[-1]["ack_slot"] == "dominant"
              and peer_frames[0]["elapsed_us"] < attempts[-1]["elapsed_us"]):
            failures.append("peer receive precedes the acknowledged transmit attempt")
        if peer_frames and peer_frames[0]["data"] != analyzer_frames[0]:
            failures.append("peer receive bytes differ from the line-analyzer request")
    else:
        outcome_counters = {1: "tx_cancelled", 2: "tx_failed", 3: "tx_unconfirmed"}
        expected_counter = outcome_counters.get(outcome)
        terminal_count = sum(report["after"][name] for name in outcome_counters.values())
        if (outcome not in outcome_counters or stop_reason != 2 or terminal.get("link_ack") is not False
                or dominant != 0 or report["after"]["tx_ack"] != 0 or report["after"]["tx_sent"] != 0
                or observed_rx
                or terminal_count != 1 or expected_counter is None or report["after"][expected_counter] != 1
                or report["after"]["tx_fault"]):
            failures.append("listen-only control must have no ACK and no peer receive")
        if recessive != len(attempts):
            failures.append("all listen-only transmit attempts must have recessive ACK slots")

    return {
        "schema": "rmec-can-active-tx-audit-result/v1",
        "passed": not failures,
        "mode": mode,
        "claim": "decoded analyzer/peer rows and the board terminal are consistent under declared source identities",
        "analyzer_source_declaration": analyzer_source,
        "peer": peer_name,
        "inputs": {
            "analyzer_capture": {"path": str(analyzer_path), "sha256": sha256_file(analyzer_path)},
            "analyzer_original": {"path": str(raw_analyzer_path), "sha256": sha256_file(raw_analyzer_path)},
            "peer_receive_log": {"path": str(peer_path), "sha256": sha256_file(peer_path)},
            "peer_original": {"path": str(raw_peer_path), "sha256": sha256_file(raw_peer_path)},
            "board_report": {"path": str(board_path), "sha256": sha256_file(board_path)},
        },
        "raw_decode_binding": {
            "status": "MANUAL_REVIEW_REQUIRED",
            "verified_by_tool": False,
            "description": "Raw analyzer and peer files are hashed independently. Their correspondence to decoded CSV rows is not automatically verified.",
        },
        "command_number": report["after"]["command_number"],
        "ticket": ticket,
        "sequence": expected_sequence,
        "expected": {"sequence": expected_sequence},
        "capture_window_us": {"start": start, "end": end},
        "analyzer_attempts": len(attempts),
        "dominant_ack_slots": dominant,
        "recessive_ack_slots": recessive,
        "peer_received_frames": len(peer_frames),
        "failures": failures,
        "limits": [
            "A passing audit compares the supplied decoded rows with the board report under operator-declared source metadata. Manually verify each decoded file against its independently preserved raw capture.",
            "The named peer receive log proves link-layer receipt only when its adapter provenance is independently verified.",
            "This audit does not establish peer application handling, bus load, general error recovery, or bus-off recovery.",
        ],
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", required=True, choices=("ack", "listen-only"))
    parser.add_argument("--analyzer", required=True, type=Path)
    parser.add_argument("--peer", required=True, type=Path)
    parser.add_argument("--board", required=True, type=Path)
    parser.add_argument("--analyzer-original", required=True, type=Path)
    parser.add_argument("--peer-original", required=True, type=Path)
    parser.add_argument("--analyzer-source", required=True)
    parser.add_argument("--peer-name", required=True)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args(argv)
    try:
        inputs = (args.analyzer.resolve(), args.peer.resolve(), args.board.resolve(),
                  args.analyzer_original.resolve(), args.peer_original.resolve())
        if args.output:
            output = args.output.resolve()
            if output in inputs or (output.exists() and any(output.samefile(path) for path in inputs)):
                raise ValueError("output path must not replace an input evidence file")
        result = audit(args.analyzer, args.peer, args.board, args.analyzer_original,
                       args.peer_original, args.analyzer_source, args.peer_name, args.mode)
        rendered = json.dumps(result, indent=2) + "\n"
        if args.output:
            args.output.write_text(rendered, encoding="utf-8")
        else:
            sys.stdout.write(rendered)
        return 0 if result["passed"] else 1
    except (OSError, ValueError, KeyError, TypeError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    raise SystemExit(main())
