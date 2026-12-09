"""Correlate single-transaction windows from the DM-MC02 P4 async bench."""

import argparse
import hashlib
import json
import re
import struct
import sys
from collections import Counter
from pathlib import Path

U32 = 0xffffffff
GAP_START = 1
GAP_TX = 4
GAP_FAULT = 8
COUNTERS = ("commands", "tx_accepted", "terminals", "rx_bytes", "rx_gaps")
OBSERVATION_SIZE = 108  # Current P4 ARM GCC layout. See the bench acceptance guide.
PEER_RX_MISSING = "peer receive window missing"
PREFIX_NOT_DRAINED = "prefix trial did not demonstrate one drained byte"
TC_TAIL_UNKNOWN = "loaded tail has no TC confirmation"


def uint(value, maximum=U32):
    if type(value) is not int or not 0 <= value <= maximum:
        raise ValueError(f"expected an integer in 0..{maximum}: {value!r}")
    return value


def boolean(value):
    if type(value) is not bool:
        raise ValueError(f"expected a boolean: {value!r}")
    return value


def hex_bytes(value):
    if value is None:
        return None
    if not isinstance(value, str) or not re.fullmatch(r"(?:[0-9a-fA-F]{2})*", value):
        raise ValueError("expected an even-length hex string or null")
    return bytes.fromhex(value)


def delta(after, before):
    return (after - before) & U32


def advance(value):
    return 1 if value == U32 else value + 1


def unique_fields(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("duplicate JSON member")
    return result


def load_input(path, raw_path):
    data = path.read_bytes()
    raw_path = raw_path or path
    raw = data if raw_path == path else raw_path.read_bytes()
    return json.loads(data, object_pairs_hook=unique_fields), raw, {
        "window_file": {"path": str(path), "sha256": hashlib.sha256(data).hexdigest()},
        "original": {"path": str(raw_path), "sha256": hashlib.sha256(raw).hexdigest()},
    }


def index_windows(document, count):
    windows = document["windows"]
    if not isinstance(windows, list):
        raise ValueError("windows must be a list")
    indexed = {}
    for window in windows:
        number = uint(window["trial"], count)
        if not number or number in indexed:
            raise ValueError(f"invalid or repeated trial {number}")
        indexed[number] = window
    return indexed


def peer_range_conflicts(peer):
    conflicts = set()
    previous_end, previous_trial = None, None
    for trial, window in sorted(peer.items()):
        start, end = uint(window["begin_record"]), uint(window["end_record"])
        if end <= start:
            raise ValueError(f"peer trial {trial} needs a nonempty capture record range")
        if previous_end is not None and start < previous_end:
            conflicts.update((trial, previous_trial))
        if previous_end is None or end > previous_end:
            previous_end, previous_trial = end, trial
    return conflicts


def unassigned_ranges(ranges, limit):
    covered_end = 0
    for start, end in sorted(ranges):
        start, end = min(start, limit), min(end, limit)
        if start > covered_end:
            yield covered_end, start
        covered_end = max(covered_end, end)
    if covered_end < limit:
        yield covered_end, limit


def check_peer_records(window, records, mismatch):
    start, end = window["begin_record"], window["end_record"]
    trial = window["trial"]
    if end > len(records) or end - start < 2:
        mismatch.append("peer record range is outside the decoded capture or lacks boundary markers")
        return
    for marker, record in (("begin", records[start]), ("end", records[end - 1])):
        if not isinstance(record, dict) or record.get("kind") != marker or uint(record.get("trial")) != trial:
            mismatch.append("peer record boundary markers do not identify this trial")
            return

    fields = {"request": "tx_hex", "received": "rx_hex", "probe": "probe_tx_hex"}
    decoded = {field: bytearray() for field in fields.values()}
    phase = -1
    for record in records[start + 1:end - 1]:
        if not isinstance(record, dict):
            raise ValueError("decoded peer records must be JSON objects")
        kind = record["kind"]
        if not isinstance(kind, str) or kind not in fields:
            mismatch.append("unexpected decoded peer record inside trial")
            return
        next_phase = tuple(fields).index(kind)
        if next_phase < phase:
            mismatch.append("decoded peer bytes are out of transaction order")
            return
        phase = next_phase
        data = hex_bytes(record["hex"])
        if not data:
            raise ValueError("decoded peer byte records require nonempty hex data")
        decoded[fields[kind]].extend(data)
    for field, data in decoded.items():
        expected = hex_bytes(window[field])
        if (expected is None and data) or (expected is not None and data != expected):
            mismatch.append(f"peer {field} disagrees with the decoded capture")


def snapshot(value):
    for field in COUNTERS + ("rx_generation",):
        uint(value[field])
    uint(value["gap_flags"], 255)
    boolean(value["tx_armed"])
    for field in ("run_status", "command_status"):
        uint(value[field])
    return value


def decode_observation(data):
    def word(offset):
        return struct.unpack_from("<I", data, offset)[0]

    result = {field: word(offset) for field, offset in (
        ("commands", 4), ("rx_bytes", 12), ("rx_gaps", 16), ("gap_flags", 20),
        ("rx_generation", 24), ("tx_started_ms", 44), ("tx_terminal_ms", 48),
        ("tx_accepted", 56), ("terminals", 60))}
    for offset in (8, 89, 90, 91, 92):
        uint(data[offset], 1)
    result.update(run_status=data[0], command_status=data[1], tx_armed=bool(data[8]))
    result["first_rx"] = dict(seen=bool(data[92]), byte=data[93], generation=word(96),
                              observed_ms=word(100), gap_flags=word(104))
    result["terminal"] = None
    if word(64) or word(68):
        result["terminal"] = {
            "ticket": {"generation": word(64), "request": word(68)},
            "outcome": ("COMPLETE", "INTERRUPTED", "FAULT")[uint(data[72], 2)],
            "end_requested": ("NONE", "TIMEOUT", "CANCEL", "STOP")[uint(data[73], 3)],
            "size": word(76), "loaded": word(80), "tc_prefix": word(84),
            "link": {"de": data[88], "usart_rx_enabled": bool(data[89])},
            "rx_turnaround_observed": bool(data[90]), "isolation_confirmed": bool(data[91]),
        }
    return result


def matching_fields(expected, observed):
    if isinstance(expected, dict):
        return isinstance(observed, dict) and all(
            key in observed and matching_fields(value, observed[key])
            for key, value in expected.items())
    return type(expected) is type(observed) and expected == observed


def check_snapshot_reads(board, raw, capture_end, covered, mismatch, unknown):
    reads = board.get("snapshot_reads", {})
    names = ["before", "after"]
    if board["kind"] == "recovery_echo":
        names.insert(0, "after_restart")
    for name in names:
        pair = reads.get(name)
        if raw is None or pair is None or board.get(name) is None:
            unknown.append(f"{name} lacks two original observation reads")
            continue
        size = OBSERVATION_SIZE
        first, repeat = pair
        first, repeat = uint(first, len(raw)), uint(repeat, len(raw))
        if repeat < first + size or repeat + size > len(raw):
            mismatch.append(f"{name} has overlapping or truncated original reads")
            continue
        if first < capture_end:
            mismatch.append(f"{name} original observation reads are out of capture order or reused")
        capture_end = max(capture_end, repeat + size)
        covered.extend(((first, first + size), (repeat, repeat + size)))
        data = raw[first:first + size]
        if data != raw[repeat:repeat + size]:
            mismatch.append(f"{name} changed between original observation reads")
        else:
            decoded = decode_observation(data)
            expected = {field: value for field, value in board[name].items() if field in decoded}
            if expected.get("first_rx") and expected["first_rx"].get("seen") is False:
                expected["first_rx"] = {field: expected["first_rx"][field]
                                        for field in ("seen", "gap_flags")}
            if not matching_fields(expected, decoded):
                mismatch.append(f"{name} JSON disagrees with the original observation reads")
    return capture_end


def ticket(terminal):
    value = terminal["ticket"]
    return uint(value["generation"]), uint(value["request"])


def terminal_info(after):
    terminal = after["terminal"]
    generation, request = ticket(terminal)
    size = uint(terminal["size"], 256)
    loaded = uint(terminal["loaded"], size)
    confirmed = uint(terminal["tc_prefix"], loaded)
    start = uint(after["tx_started_ms"])
    end = uint(after["tx_terminal_ms"])
    link = terminal["link"]
    de = uint(link["de"], 2)
    receiver = boolean(link["usart_rx_enabled"])
    turnaround = boolean(terminal["rx_turnaround_observed"])
    isolated = boolean(terminal["isolation_confirmed"])
    if not generation or not request or not size or delta(end, start) > U32 // 2:
        raise ValueError("invalid terminal ticket, size or MCU time order")
    info = {
        "ticket": {"generation": generation, "request": request},
        "size": size, "loaded": loaded, "tc_prefix": confirmed,
        "unconfirmed_loaded": loaded - confirmed,
        "outcome": terminal["outcome"], "end_requested": terminal["end_requested"],
        "mcu_de_sample": de, "mcu_usart_rx_enabled": receiver,
        "mcu_rx_turnaround_observed": turnaround, "isolation_confirmed": isolated,
        "tx_started_ms": start, "tx_terminal_ms": end,
    }
    return info


def check_recovery(board, previous, before, mismatch, unknown):
    restart = board.get("after_restart")
    if previous is None or previous.get("terminal") is None or restart is None:
        unknown.append("missing preceding terminal or RX-only recovery checkpoint")
        return
    restart = snapshot(restart)
    if restart.get("terminal") is None:
        unknown.append("RX-only recovery checkpoint lacks the preceding terminal ticket")
    elif ticket(restart["terminal"]) != ticket(previous["terminal"]):
        mismatch.append("terminal ticket changed at the RX-only recovery checkpoint")
    for point, earlier, armed in ((restart, previous, False), (before, restart, True)):
        if (delta(point["commands"], earlier["commands"]) != 1
                or point["run_status"] != 0 or point["command_status"] != 0
                or point["tx_armed"] != armed
                or point["rx_generation"] != advance(earlier["rx_generation"])
                or not point["gap_flags"] & GAP_START
                or any(point[field] != earlier[field] for field in ("tx_accepted", "terminals"))):
            mismatch.append("expected successful RX-only restart then TX arm, each with a new generation")
            break
        if (delta(point["rx_gaps"], earlier["rx_gaps"]) != 1 or point["gap_flags"] != GAP_START
                or point["rx_bytes"] != earlier["rx_bytes"]):
            unknown.append("unexpected traffic or GAP across the recovery checkpoints")
    if not previous["rx_generation"]:
        unknown.append("preceding RX generation was not captured")


def check_first_rx(after, probe, info, mismatch, unknown):
    first = after.get("first_rx")
    if first is None:
        unknown.append("first_rx snapshot missing")
        return None
    seen = boolean(first["seen"])
    gaps = uint(first["gap_flags"], 255)
    result = {"seen": seen, "gap_flags": gaps, "byte": None,
              "generation": None, "observed_ms": None}
    if seen:
        result.update(byte=uint(first["byte"], 255), generation=uint(first["generation"]),
                      observed_ms=uint(first["observed_ms"]))
        if (not info["mcu_rx_turnaround_observed"]
                or result["generation"] != info["ticket"]["generation"]
                or delta(result["observed_ms"], info["tx_terminal_ms"]) > U32 // 2):
            mismatch.append("first_rx does not belong to this terminal and generation")
        if not probe:
            unknown.append("first_rx has no recorded peer probe")
        elif probe != bytes([result["byte"]]):
            mismatch.append("first_rx disagrees with the peer's post-terminal byte")
    elif probe:
        unknown.append("peer probe has no captured first_rx")
    if probe is None:
        unknown.append("post-terminal peer window missing")
    if gaps & ~GAP_TX:
        unknown.append("GAP before first_rx prevents continuity")
    return result


def audit_window(board, peer, previous, seen_tickets, seen_sequences):
    mismatch, unknown = [], []
    before = snapshot(board["before"])
    after = snapshot(board["after"])
    kind = board["kind"]
    if kind not in ("echo", "cancel", "timeout", "recovery_echo"):
        raise ValueError(f"unsupported P4 trial kind: {kind!r}")
    recovering = kind == "recovery_echo"
    echo = kind in ("echo", "recovery_echo")
    if recovering:
        check_recovery(board, previous, before, mismatch, unknown)
    elif previous is not None and any(
            before[field] != previous[field] for field in ("tx_accepted", "terminals", "commands", "rx_generation")):
        mismatch.append("unrecorded command, generation or transaction between trials")
    elif previous is not None and any(before[field] != previous[field] for field in ("tx_armed", "run_status")):
        mismatch.append("unrecorded arm or run-state transition between trials")
    elif previous is not None and any(before[field] != previous[field] for field in ("rx_bytes", "rx_gaps")):
        unknown.append("receiver traffic or GAP between recorded windows")

    if not before["tx_armed"] or before["run_status"] != 0:
        mismatch.append("trial did not begin in an armed and running generation")
    if any(point["tx_accepted"] != point["terminals"] for point in (before, after)):
        mismatch.append("capture boundary has an outstanding request")
    for field in ("tx_accepted", "terminals"):
        if delta(after[field], before[field]) != 1:
            mismatch.append(f"{field} must advance exactly once")
    if delta(after["commands"], before["commands"]) != (0 if echo else 1):
        mismatch.append("unexpected bench command count within trial")
    if not echo and after["command_status"] != 0:
        mismatch.append("prefix command failed")
    if after.get("terminal") is None:
        return None, None, mismatch, unknown + ["terminal snapshot missing"]

    terminal = after["terminal"]
    info = terminal_info(after)
    identity = ticket(terminal)
    if seen_tickets[identity] > 1 or (
            before.get("terminal") is not None
            and identity[1] != advance(ticket(before["terminal"])[1])):
        mismatch.append("duplicate or non-consecutive terminal ticket")
    if not before["terminals"] and before.get("terminal") is None and identity[1] != 1:
        unknown.append("missing terminal history before trial")
    if before["terminals"] and before.get("terminal") is None:
        unknown.append("previous terminal ticket missing")
    if previous is not None and previous.get("terminal") is not None:
        if before.get("terminal") is None or ticket(before["terminal"]) != ticket(previous["terminal"]):
            mismatch.append("terminal history changed before the next trial")
        if delta(info["tx_started_ms"], uint(previous["tx_terminal_ms"])) > U32 // 2:
            mismatch.append("submission predates the previous terminal in MCU tick order")
    if any(point["rx_generation"] != identity[0] for point in (before, after)):
        mismatch.append("terminal generation disagrees with capture window")

    own_request = hex_bytes(peer["tx_hex"]) if peer else None
    received = hex_bytes(peer["rx_hex"]) if peer else None
    probe = hex_bytes(peer["probe_tx_hex"]) if peer else None
    if probe is not None and len(probe) > 1:
        raise ValueError("probe_tx_hex must contain at most one byte")
    if own_request is None:
        unknown.append("peer stimulus window missing")
    if received is None:
        unknown.append(PEER_RX_MISSING)

    loaded, confirmed = info["loaded"], info["tc_prefix"]
    outcome = info["outcome"]
    if echo:
        expected = None
        if own_request is not None:
            if len(own_request) != 4 or own_request[:3] != b"\xa5\x5a\x52":
                mismatch.append("invalid peer echo request")
            else:
                expected = b"\xa5\x5a\x72" + own_request[3:]
                if seen_sequences[own_request[3]] > 1:
                    mismatch.append("echo sequence was reused in this capture")
        if (info["size"], loaded, confirmed, outcome, info["end_requested"]) != (4, 4, 4, "COMPLETE", "NONE"):
            mismatch.append("echo did not produce a complete four-byte terminal")
    else:
        expected = b"\xc3\x69\x96" if kind == "cancel" else b"\x3c\x69\x96"
        if own_request:
            mismatch.append("prefix window contains an unexpected peer request")
        if info["size"] != 3 or loaded > 1 or info["end_requested"] != kind.upper() or outcome not in ("INTERRUPTED", "FAULT"):
            mismatch.append("terminal disagrees with the P4 prefix command")
        if not loaded or outcome == "FAULT":
            unknown.append(PREFIX_NOT_DRAINED)

    if expected is not None and received is not None:
        if not expected[:loaded].startswith(received) or len(received) < confirmed:
            mismatch.append("peer bytes disagree with loaded request or TC-confirmed prefix")
    if outcome in ("COMPLETE", "INTERRUPTED"):
        if info["isolation_confirmed"]:
            mismatch.append("only the forced FAULT path can confirm isolation")
        if (confirmed != loaded or info["mcu_rx_turnaround_observed"] != (loaded > 0)
                or (loaded > 0 and (info["mcu_de_sample"] != 1 or not info["mcu_usart_rx_enabled"]))
                or not after["tx_armed"] or after["run_status"] != 0):
            mismatch.append("terminal disagrees with the MCU direction, TC or bench state")
    elif outcome == "FAULT":
        if not loaded or info["mcu_rx_turnaround_observed"] or info["end_requested"] == "NONE":
            mismatch.append("FAULT requires a loaded request with an abort reason and no completed turnaround")
        if info["isolation_confirmed"] and info["mcu_usart_rx_enabled"]:
            mismatch.append("confirmed H7 isolation requires the USART receiver to be disabled")
        if after["tx_armed"] or after["run_status"] != 7:  # RMEC_ERROR_HARDWARE
            mismatch.append("FAULT requires disarmed TX and a hardware error status")
    if loaded != confirmed:
        unknown.append(TC_TAIL_UNKNOWN)

    first = check_first_rx(after, probe, info, mismatch, unknown)
    info.update(
        expected_loaded_hex=None if expected is None else expected[:loaded].hex(),
        expected_tc_prefix_hex=None if expected is None else expected[:confirmed].hex(),
        peer_rx_hex=None if received is None else received.hex(),
        peer_probe_tx_hex=None if probe is None else probe.hex(),
        rx_gap_delta=delta(after["rx_gaps"], before["rx_gaps"]),
        last_gap_flags=after["gap_flags"],
    )
    if outcome != "FAULT":
        expected_gaps = int(loaded > 0)
        if delta(after["rx_gaps"], before["rx_gaps"]) != expected_gaps or (
                expected_gaps and after["gap_flags"] != GAP_TX):
            unknown.append("GAP count or flags cannot establish an uninterrupted trial")
    elif (info["rx_gap_delta"], after["gap_flags"]) not in ((2, GAP_FAULT), (1, GAP_TX | GAP_FAULT)):
        unknown.append("fault window lacks the expected TX and FAULT GAP evidence")
    if (own_request is not None and probe is not None and not (first and first["seen"] and not probe)
            and delta(after["rx_bytes"], before["rx_bytes"]) != len(own_request) + len(probe)):
        mismatch.append("board RX byte count disagrees with the peer window")
    return info, first, mismatch, unknown


def audit(board_document, peer_document, board_raw=None, peer_records=None):
    session = board_document["session"]
    count = uint(board_document["expected_trials"])
    if (not isinstance(session, str) or not session.strip() or session != peer_document["session"]
            or not count or count != uint(peer_document["expected_trials"])):
        raise ValueError("session and positive expected_trials must agree")
    board = index_windows(board_document, count)
    peer = index_windows(peer_document, count)
    records = None
    if peer_records is not None:
        records = peer_records["records"]
        if peer_records["session"] != session or not isinstance(records, list):
            raise ValueError("decoded peer records must be a list from the same session")
    if board_raw is not None and board_document.get("snapshot_size") != OBSERVATION_SIZE:
        raise ValueError(f"snapshot_size must be {OBSERVATION_SIZE} for this MC02 layout")
    capture_end = 0
    covered_board_reads = []
    overlapping_peer = peer_range_conflicts(peer)
    seen_tickets = Counter(ticket(window["after"]["terminal"]) for window in board.values()
                           if window["after"].get("terminal") is not None)
    peer_requests = (hex_bytes(window["tx_hex"]) for window in peer.values())
    seen_sequences = Counter(request[3] for request in peer_requests
                             if request is not None and len(request) == 4 and request[:3] == b"\xa5\x5a\x52")
    trials = []
    previous = None
    previous_recovery_anchor = False
    # A missing range is recorded by its IDs present in neither input. Bound
    # iteration to captured IDs, even when the declared trial count is large.
    last = 0
    for number in sorted(board.keys() | peer.keys()):
        if number > last + 1:
            trials.append({"trial_range": [last + 1, number - 1], "status": "UNKNOWN",
                           "reasons": ["both trial windows missing"]})
        if number not in board:
            trials.append({"trial": number, "status": "UNKNOWN", "reasons": ["board window missing"]})
            previous = None
            previous_recovery_anchor = False
        else:
            info, first, mismatch, unknown = audit_window(
                board[number], peer.get(number), previous if number == last + 1 else None,
                seen_tickets, seen_sequences)
            capture_end = check_snapshot_reads(board[number], board_raw, capture_end,
                                               covered_board_reads, mismatch, unknown)
            if number in overlapping_peer:
                mismatch.append("peer capture records overlap or are out of trial order")
            if records is not None and number in peer:
                check_peer_records(peer[number], records, mismatch)
            if number > 1 and (number != last + 1 or previous is None):
                unknown.append("preceding trial window missing")
            if number > 1 and number - 1 not in peer:
                unknown.append("preceding peer window missing")
            if board[number]["kind"] == "recovery_echo" and not previous_recovery_anchor:
                unknown.append("preceding terminal lacks independent recovery evidence")
            status = "MISMATCH" if mismatch else "UNKNOWN" if unknown else "MATCH"
            trials.append({"trial": number, "kind": board[number]["kind"], "terminal": info,
                           "first_rx": first, "status": status, "reasons": mismatch + unknown})
            previous = board[number]["after"]
            # A verified force-isolation path can anchor restart, even when
            # the old loaded byte's TC and peer reception remain unknown.
            previous_recovery_anchor = status == "MATCH" or bool(
                not mismatch and info and info["outcome"] == "FAULT"
                and info["unconfirmed_loaded"] and info["isolation_confirmed"]
                and info["mcu_de_sample"] == 1
                and set(unknown) <= {TC_TAIL_UNKNOWN, PREFIX_NOT_DRAINED, PEER_RX_MISSING})
        last = number
    if last < count:
        trials.append({"trial_range": [last + 1, count], "status": "UNKNOWN",
                       "reasons": ["both trial windows missing"]})
    statuses = {trial["status"] for trial in trials}
    peer_ranges = ((window["begin_record"], window["end_record"]) for window in peer.values())
    unassigned_peer = [
        {"begin_record": begin, "end_record": end}
        for begin, end in unassigned_ranges(peer_ranges, len(records))
    ] if records is not None else []
    unassigned_board = [
        {"begin_byte": begin, "end_byte": end}
        for begin, end in unassigned_ranges(covered_board_reads, len(board_raw))
    ] if board_raw is not None else []
    status = "MATCH"
    if unassigned_peer or unassigned_board or "MISMATCH" in statuses:
        status = "MISMATCH"
    elif "UNKNOWN" in statuses:
        status = "UNKNOWN"
    return {"session": session, "expected_trials": count, "status": status,
            "trials": trials, "peer_records": "CHECKED" if records is not None else "NOT_CHECKED",
            "unassigned_peer_record_ranges": unassigned_peer,
            "unassigned_board_byte_ranges": unassigned_board,
            "physical_evidence": {"de_timing": "NOT_ASSESSED", "tc_timing": "NOT_ASSESSED",
                                  "differential_release": "NOT_ASSESSED"}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("board", type=Path, help="board snapshot windows in JSON")
    parser.add_argument("peer", type=Path, help="peer capture windows in JSON")
    parser.add_argument("--board-raw", type=Path, help="binary bundle of independent GDB observation dumps")
    parser.add_argument("--peer-raw", type=Path, help="original peer log if exported separately")
    parser.add_argument("--peer-records", type=Path, help="ordered decoded peer records with trial boundary markers")
    args = parser.parse_args()
    if args.peer_records is not None and args.peer_raw is None:
        parser.error("--peer-records requires --peer-raw")
    try:
        board, board_bytes, board_source = load_input(args.board, args.board_raw)
        peer, peer_bytes, peer_source = load_input(args.peer, args.peer_raw)
        records, records_source = None, None
        if args.peer_records is not None:
            sources = (args.board, args.peer, args.board_raw, args.peer_records)
            if any(path is not None and args.peer_raw.samefile(path) for path in sources):
                raise ValueError("original peer capture must be a separate file from other evidence inputs")
            if not peer_bytes:
                raise ValueError("original peer capture is empty")
            records, _, records_source = load_input(args.peer_records, None)
            if records["original_sha256"] != peer_source["original"]["sha256"]:
                raise ValueError("decoded peer export does not identify the supplied original capture")
        report = audit(board, peer, board_bytes if args.board_raw else None, records)
    except (OSError, ValueError, TypeError, KeyError) as error:
        parser.exit(2, f"P4 evidence input error: {error}\n")
    report["inputs"] = {"board": board_source, "peer": peer_source}
    if records_source is not None:
        report["inputs"]["peer_records"] = records_source["original"]
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "MATCH" else 1


if __name__ == "__main__":
    sys.exit(main())
