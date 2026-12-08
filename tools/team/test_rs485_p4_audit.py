import copy
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from rs485_p4_audit import U32, audit


def checkpoint(*, commands=1, completed=0, generation=2, armed=True, rx_bytes=0, rx_gaps=2):
    return dict(commands=commands, tx_accepted=completed, terminals=completed,
                rx_generation=generation, tx_armed=armed, rx_bytes=rx_bytes,
                rx_gaps=rx_gaps, gap_flags=1, run_status=0, command_status=0)


def window(before, trial, kind, sequence=0x71, probe=0x81):
    echo = kind in ("echo", "recovery_echo")
    generation = before["rx_generation"]
    previous_terminal = before.get("terminal")
    request = 1 if previous_terminal is None else previous_terminal["ticket"]["request"] + 1
    request = 1 if request > U32 else request
    size, loaded = (4, 4) if echo else (3, 1)
    terminal = {
        "ticket": {"generation": generation, "request": request},
        "size": size, "loaded": loaded, "tc_prefix": loaded,
        "outcome": "COMPLETE" if echo else "INTERRUPTED",
        "end_requested": "NONE" if echo else kind.upper(),
        "link": {"de": 1, "usart_rx_enabled": True},
        "rx_turnaround_observed": True, "isolation_confirmed": False,
    }
    first = dict(seen=probe is not None, byte=probe, generation=generation,
                 observed_ms=14, gap_flags=0)
    after = dict(before, tx_accepted=(before["tx_accepted"] + 1) & U32,
                 terminals=(before["terminals"] + 1) & U32,
                 commands=(before["commands"] + int(not echo)) & U32,
                 rx_bytes=(before["rx_bytes"] + (4 if echo else 0) + int(probe is not None)) & U32,
                 rx_gaps=(before["rx_gaps"] + 1) & U32, gap_flags=4, terminal=terminal,
                 tx_started_ms=10 * trial, tx_terminal_ms=10 * trial + 3, first_rx=first)
    first["observed_ms"] = after["tx_terminal_ms"] + 1
    rx = f"a55a72{sequence:02x}" if echo else ("c3" if kind == "cancel" else "3c")
    return dict(trial=trial, kind=kind, before=copy.deepcopy(before), after=after), {
        "trial": trial, "begin_record": 10 * trial, "end_record": 10 * trial + 5,
        "tx_hex": f"a55a52{sequence:02x}" if echo else "",
        "rx_hex": rx, "probe_tx_hex": "" if probe is None else f"{probe:02x}",
    }


def observation_bytes(point):
    raw = bytearray(108)
    for name, offset in (("commands", 4), ("rx_bytes", 12), ("rx_gaps", 16),
                         ("gap_flags", 20), ("rx_generation", 24), ("tx_started_ms", 44),
                         ("tx_terminal_ms", 48), ("tx_accepted", 56), ("terminals", 60)):
        struct.pack_into("<I", raw, offset, point.get(name, 0))
    raw[0], raw[1], raw[8] = point["run_status"], point["command_status"], point["tx_armed"]
    if terminal := point.get("terminal"):
        ticket = terminal["ticket"]
        struct.pack_into("<II", raw, 64, ticket["generation"], ticket["request"])
        if "size" in terminal:
            raw[72] = ("COMPLETE", "INTERRUPTED", "FAULT").index(terminal["outcome"])
            raw[73] = ("NONE", "TIMEOUT", "CANCEL", "STOP").index(terminal["end_requested"])
            struct.pack_into("<III", raw, 76, terminal["size"], terminal["loaded"], terminal["tc_prefix"])
            raw[88:92] = bytes((terminal["link"]["de"], terminal["link"]["usart_rx_enabled"],
                                terminal["rx_turnaround_observed"], terminal["isolation_confirmed"]))
    if first := point.get("first_rx"):
        raw[92], raw[93] = first["seen"], first["byte"] or 0
        struct.pack_into("<III", raw, 96, first["generation"], first["observed_ms"], first["gap_flags"])
    return raw


def raw_reads(board):
    raw = bytearray()
    board["snapshot_size"] = 108
    for row in board["windows"]:
        ranges = row["snapshot_reads"] = {}
        for name in ("after_restart", "before", "after"):
            if name in row:
                data = observation_bytes(row[name])
                ranges[name] = [len(raw), len(raw) + len(data)]
                raw.extend(data * 2)
    return raw


def audit_captured(board, peer):
    return audit(board, peer, raw_reads(board))


def documents(*pairs):
    board, peer = zip(*pairs)
    common = dict(session="example-p4-boot", expected_trials=len(pairs))
    return dict(common, windows=list(board)), dict(common, windows=list(peer))


class P4AuditTest(unittest.TestCase):
    def test_echo_cancel_timeout_and_recovery_echo(self):
        echo = window(checkpoint(), 1, "echo")
        cancel = window(echo[0]["after"], 2, "cancel")
        timeout = window(cancel[0]["after"], 3, "timeout", probe=None)
        previous = timeout[0]["after"]
        restart = dict(previous, commands=previous["commands"] + 1, rx_generation=3,
                       rx_gaps=previous["rx_gaps"] + 1, gap_flags=1, tx_armed=False)
        armed = dict(restart, commands=restart["commands"] + 1, rx_generation=4,
                     rx_gaps=restart["rx_gaps"] + 1, tx_armed=True)
        recovered = window(armed, 4, "recovery_echo", 0x72)
        recovered[0]["after_restart"] = restart
        result = audit_captured(*documents(echo, cancel, timeout, recovered))
        self.assertEqual(result["status"], "MATCH")
        self.assertEqual(result["trials"][1]["terminal"]["expected_tc_prefix_hex"], "c3")
        self.assertEqual(result["trials"][3]["terminal"]["ticket"], {"generation": 4, "request": 4})
        self.assertEqual(set(result["physical_evidence"].values()), {"NOT_ASSESSED"})

        recovered[1]["rx_hex"] = echo[1]["rx_hex"]
        self.assertEqual(audit_captured(*documents(echo, cancel, timeout, recovered))["trials"][-1]["status"], "MISMATCH")
        recovered[1]["rx_hex"] = "a55a7272"
        timeout[1]["rx_hex"] = None
        self.assertEqual(audit_captured(*documents(echo, cancel, timeout, recovered))["trials"][-1]["status"], "UNKNOWN")
        timeout[1]["rx_hex"] = "3c"
        del recovered[0]["after_restart"]
        self.assertEqual(audit_captured(*documents(echo, cancel, timeout, recovered))["trials"][-1]["status"], "UNKNOWN")

    def test_missing_windows_and_old_ticket(self):
        first = window(checkpoint(), 1, "echo")
        second = window(first[0]["after"], 2, "cancel")
        third = window(second[0]["after"], 3, "echo", 0x72)
        board, peer = documents(first, second, third)
        for doc in (board, peer):
            del doc["windows"][1]
        result = audit_captured(board, peer)
        self.assertEqual(result["status"], "UNKNOWN")
        self.assertEqual(result["trials"][1]["trial_range"], [2, 2])
        self.assertEqual(result["trials"][2]["status"], "UNKNOWN")
        board, peer = documents(first, second, third)
        del peer["windows"][1]
        result = audit_captured(board, peer)
        self.assertEqual([trial["status"] for trial in result["trials"]], ["MATCH", "UNKNOWN", "UNKNOWN"])
        board, peer = documents(first, second)
        second[0]["after"]["terminal"]["ticket"] = first[0]["after"]["terminal"]["ticket"]
        result = audit_captured(board, peer)
        self.assertEqual([trial["status"] for trial in result["trials"]], ["MISMATCH", "MISMATCH"])

    def test_fault_unknown_tail_and_stale_first_rx(self):
        board, peer = documents(window(checkpoint(), 1, "timeout", probe=None))
        after = board["windows"][0]["after"]
        after.update(tx_armed=False, run_status=7, gap_flags=8)
        after["terminal"].update(tc_prefix=0, outcome="FAULT",
                                 rx_turnaround_observed=False, isolation_confirmed=True,
                                 link=dict(de=1, usart_rx_enabled=False))
        peer["windows"][0].update(rx_hex=None, probe_tx_hex=None)
        row = audit_captured(board, peer)["trials"][0]
        self.assertEqual(row["status"], "UNKNOWN")
        self.assertEqual(row["terminal"]["unconfirmed_loaded"], 1)
        self.assertIsNone(row["terminal"]["peer_rx_hex"])
        after["first_rx"].update(seen=True, byte=0x81, generation=1)
        self.assertEqual(audit_captured(board, peer)["status"], "MISMATCH")

    def test_old_prefix_and_extra_suffix(self):
        board, peer = documents(window(checkpoint(), 1, "cancel"))
        for received in ("3c", "c369", ""):
            with self.subTest(received=received):
                peer["windows"][0]["rx_hex"] = received
                self.assertEqual(audit_captured(board, peer)["status"], "MISMATCH")
        first = window(checkpoint(), 1, "cancel")
        second = window(first[0]["after"], 2, "cancel")
        second[1].update(begin_record=first[1]["begin_record"], end_record=first[1]["end_record"])
        result = audit_captured(*documents(first, second))
        self.assertEqual([row["status"] for row in result["trials"]], ["MISMATCH", "MISMATCH"])

    def test_unobserved_probe_gap_and_counter_wrap(self):
        board, peer = documents(window(checkpoint(completed=U32, rx_bytes=U32, rx_gaps=U32), 1, "echo"))
        before, after = board["windows"][0]["before"], board["windows"][0]["after"]
        before["terminal"] = {"ticket": {"generation": 2, "request": U32}}
        after["tx_started_ms"], after["tx_terminal_ms"] = U32, 0
        self.assertEqual(audit_captured(board, peer)["status"], "MATCH")
        peer["windows"][0]["probe_tx_hex"] = ""
        self.assertEqual(audit_captured(board, peer)["status"], "UNKNOWN")
        peer["windows"][0]["probe_tx_hex"] = "81"
        after["first_rx"]["gap_flags"] = 16
        self.assertEqual(audit_captured(board, peer)["status"], "UNKNOWN")
        after["first_rx"].update(gap_flags=0, seen=False)
        self.assertEqual(audit_captured(board, peer)["status"], "UNKNOWN")
        after["terminals"] = U32
        self.assertEqual(audit_captured(board, peer)["status"], "MISMATCH")

    def test_raw_reads_must_be_independent_stable_and_match_json(self):
        board, peer = documents(window(checkpoint(), 1, "echo"))
        raw = raw_reads(board)
        row = board["windows"][0]
        self.assertEqual(audit(board, peer)["status"], "UNKNOWN")
        self.assertEqual(audit(board, peer, raw)["status"], "MATCH")
        row["after"]["first_rx"]["observed_ms"] += 1
        self.assertEqual(audit(board, peer, raw)["status"], "MISMATCH")
        row["after"]["first_rx"]["observed_ms"] -= 1
        first, repeat = row["snapshot_reads"]["after"]
        raw[repeat + 60] ^= 1
        self.assertEqual(audit(board, peer, raw)["status"], "MISMATCH")
        row["snapshot_reads"]["after"] = [first, first]
        self.assertEqual(audit(board, peer, raw)["status"], "MISMATCH")

    def test_raw_reads_must_follow_trial_and_checkpoint_order(self):
        first = window(checkpoint(), 1, "echo")
        second = window(first[0]["after"], 2, "echo", 0x72)
        board, peer = documents(first, second)
        board["windows"].reverse()
        raw = raw_reads(board)
        board["windows"].reverse()
        self.assertEqual(audit(board, peer, raw)["status"], "MISMATCH")

        board, peer = documents(first)
        pair_size = 216
        raw = raw_reads(board)
        row = board["windows"][0]
        row["snapshot_reads"] = {"before": [216, 324], "after": [0, 108]}
        reversed_raw = raw[pair_size:] + raw[:pair_size]
        self.assertEqual(audit(board, peer, reversed_raw)["status"], "MISMATCH")

    def test_unindexed_board_reads_reject_the_session(self):
        for offset in (0, 108, 216, 432):
            with self.subTest(offset=offset):
                board, peer = documents(window(checkpoint(), 1, "echo"))
                raw = raw_reads(board)
                extra = raw[:108]
                raw[offset:offset] = extra
                reads = board["windows"][0]["snapshot_reads"]
                for name, pair in reads.items():
                    reads[name] = [position + len(extra) if position >= offset else position
                                   for position in pair]
                report = audit(board, peer, raw)
                self.assertEqual(report["status"], "MISMATCH")
                self.assertEqual(report["trials"][0]["status"], "MATCH")
                self.assertEqual(report["unassigned_board_byte_ranges"], [
                    {"begin_byte": offset, "end_byte": offset + len(extra)},
                ])

    def test_impossible_terminal_even_with_matching_binary_reads(self):
        board, peer = documents(window(checkpoint(), 1, "echo"))
        board["windows"][0]["after"]["terminal"]["isolation_confirmed"] = True
        result = audit_captured(board, peer)
        self.assertEqual(result["status"], "MISMATCH")
        self.assertTrue(any("isolation" in reason for reason in result["trials"][0]["reasons"]))
        board, peer = documents(window(checkpoint(), 1, "cancel"))
        board["windows"][0]["after"]["terminal"]["isolation_confirmed"] = True
        self.assertEqual(audit_captured(board, peer)["status"], "MISMATCH")

    def test_ordinary_echo_cannot_skip_recovery_after_a_fault(self):
        fault = window(checkpoint(), 1, "timeout", probe=None)
        previous = fault[0]["after"]
        previous.update(tx_armed=False, run_status=7, gap_flags=8, rx_gaps=4)
        previous["terminal"].update(tc_prefix=0, outcome="FAULT", rx_turnaround_observed=False,
                                    isolation_confirmed=True, link=dict(de=1, usart_rx_enabled=False))
        fault[1]["rx_hex"] = None
        echo = window(dict(previous, tx_armed=True, run_status=0), 2, "echo", 0x72)
        result = audit_captured(*documents(fault, echo))
        self.assertEqual([row["status"] for row in result["trials"]], ["UNKNOWN", "MISMATCH"])
        self.assertIn("unrecorded arm or run-state transition between trials", result["trials"][1]["reasons"])

    def test_recovery_can_match_with_a_previous_unconfirmed_tc_tail(self):
        fault = window(checkpoint(), 1, "timeout", probe=None)
        previous = fault[0]["after"]
        previous.update(tx_armed=False, run_status=7, gap_flags=8, rx_gaps=4)
        previous["terminal"].update(tc_prefix=0, outcome="FAULT", rx_turnaround_observed=False,
                                    isolation_confirmed=True, link=dict(de=1, usart_rx_enabled=False))
        fault[1]["rx_hex"] = None
        restart = dict(previous, commands=previous["commands"] + 1, rx_generation=3,
                       rx_gaps=5, gap_flags=1, tx_armed=False, run_status=0)
        before = dict(restart, commands=restart["commands"] + 1, rx_generation=4,
                      rx_gaps=6, tx_armed=True)
        recovered = window(before, 2, "recovery_echo", 0x72)
        recovered[0]["after_restart"] = restart
        board, peer = documents(fault, recovered)
        result = audit_captured(board, peer)
        self.assertEqual(result["status"], "UNKNOWN")
        self.assertEqual([row["status"] for row in result["trials"]], ["UNKNOWN", "MATCH"])
        self.assertEqual(result["trials"][0]["terminal"]["unconfirmed_loaded"], 1)

        raw = raw_reads(board)
        reads = recovered[0]["snapshot_reads"]
        restart_offset = reads["after_restart"][0]
        before_offset = reads["before"][0]
        after_offset = reads["after"][0]
        raw = (raw[:restart_offset] + raw[before_offset:after_offset]
               + raw[restart_offset:before_offset] + raw[after_offset:])
        reads["before"], reads["after_restart"] = reads["after_restart"], reads["before"]
        self.assertEqual(audit(board, peer, raw)["trials"][-1]["status"], "MISMATCH")

        previous["rx_gaps"] -= 1
        self.assertNotEqual(audit_captured(board, peer)["trials"][-1]["status"], "MATCH")
        previous["rx_gaps"] += 1
        del fault[0]["after"]["first_rx"]
        self.assertEqual(audit_captured(board, peer)["trials"][-1]["status"], "UNKNOWN")

    def test_cli_preserves_original_hashes(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            board, peer = documents(window(checkpoint(), 1, "echo"))
            board_path, peer_path = directory / "board.json", directory / "peer.json"
            board_raw, peer_raw = directory / "gdb.bin", directory / "capture.log"
            board_raw.write_bytes(raw_reads(board))
            for path, data in ((board_path, board), (peer_path, peer)):
                path.write_text(json.dumps(data), encoding="utf-8")
            peer_raw.write_bytes(b"peer capture\n")
            cmd = [sys.executable, str(Path(__file__).with_name("rs485_p4_audit.py")),
                   str(board_path), str(peer_path), "--board-raw", str(board_raw),
                   "--peer-raw", str(peer_raw)]
            run = subprocess.run(cmd, capture_output=True, text=True, check=True)
            result = json.loads(run.stdout)
            self.assertEqual(result["status"], "MATCH")
            for side, path in (("board", board_raw), ("peer", peer_raw)):
                self.assertEqual(result["inputs"][side]["original"]["sha256"],
                                 hashlib.sha256(path.read_bytes()).hexdigest())
            peer["windows"][0]["rx_hex"] = "a55a72a5"
            peer_path.write_text(json.dumps(peer), encoding="utf-8")
            run = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(run.returncode, 1)
            self.assertEqual(json.loads(run.stdout)["status"], "MISMATCH")

    def test_ordered_export_reports_unassigned_records_before_and_between_trials(self):
        first = window(checkpoint(), 1, "echo")
        second = window(first[0]["after"], 2, "echo", sequence=0x72)
        board, peer = documents(first, second)
        records = [{"kind": "received", "hex": "ff"}]
        for row in peer["windows"]:
            row["begin_record"] = len(records)
            records.extend([
                {"kind": "begin", "trial": row["trial"]},
                {"kind": "request", "hex": row["tx_hex"]},
                {"kind": "received", "hex": row["rx_hex"]},
                {"kind": "probe", "hex": row["probe_tx_hex"]},
                {"kind": "end", "trial": row["trial"]},
            ])
            row["end_record"] = len(records)
            if row["trial"] == 1:
                records.append({"kind": "received", "hex": "ee"})
        export = {"session": peer["session"], "records": records}
        report = audit(board, peer, raw_reads(board), export)
        self.assertEqual(report["status"], "MISMATCH")
        self.assertEqual([trial["status"] for trial in report["trials"]], ["MATCH", "MATCH"])
        self.assertEqual(report["unassigned_peer_record_ranges"], [
            {"begin_record": 0, "end_record": 1}, {"begin_record": 6, "end_record": 7},
        ])

    def test_cli_checks_peer_window_against_ordered_export(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            board, peer = documents(window(checkpoint(), 1, "echo"))
            board_path, peer_path = directory / "board.json", directory / "peer.json"
            board_raw, peer_raw = directory / "gdb.bin", directory / "capture.log"
            export_path = directory / "records.json"
            board_raw.write_bytes(raw_reads(board))
            peer_raw.write_bytes(b"synthetic original log")
            export = {
                "session": board["session"],
                "original_sha256": hashlib.sha256(peer_raw.read_bytes()).hexdigest(),
                "records": [
                    {"kind": "begin", "trial": 1},
                    {"kind": "request", "hex": "a55a5271"},
                    {"kind": "received", "hex": "a55a"},
                    {"kind": "received", "hex": "7271"},
                    {"kind": "probe", "hex": "81"},
                    {"kind": "end", "trial": 1},
                ],
            }
            row = peer["windows"][0]
            row.update(begin_record=0, end_record=len(export["records"]))
            for path, data in ((board_path, board), (peer_path, peer)):
                path.write_text(json.dumps(data), encoding="utf-8")
            command = [sys.executable, str(Path(__file__).with_name("rs485_p4_audit.py")),
                       str(board_path), str(peer_path), "--board-raw", str(board_raw),
                       "--peer-raw", str(peer_raw), "--peer-records", str(export_path)]

            def run(records, code):
                export_path.write_text(json.dumps(records), encoding="utf-8")
                result = subprocess.run(command, capture_output=True, text=True)
                self.assertEqual(result.returncode, code, result.stderr or result.stdout)
                return json.loads(result.stdout) if code != 2 else result.stderr

            report = run(export, 0)
            self.assertEqual(report["peer_records"], "CHECKED")
            self.assertEqual(report["trials"][0]["status"], "MATCH")
            self.assertEqual(report["inputs"]["peer_records"]["sha256"],
                             hashlib.sha256(export_path.read_bytes()).hexdigest())
            self.assertEqual(set(report["physical_evidence"].values()), {"NOT_ASSESSED"})

            trailing = {**export, "records": [*export["records"], {"kind": "received", "hex": "ff"}]}
            report = run(trailing, 1)
            self.assertEqual(report["status"], "MISMATCH")
            self.assertEqual(report["trials"][0]["status"], "MATCH")
            self.assertEqual(report["unassigned_peer_record_ranges"], [{"begin_record": 6, "end_record": 7}])

            altered = copy.deepcopy(export)
            altered["records"][3]["hex"] = "7272"
            self.assertIn("peer rx_hex disagrees", run(altered, 1)["trials"][0]["reasons"][-1])
            altered = copy.deepcopy(export)
            altered["records"][1], altered["records"][4] = altered["records"][4], altered["records"][1]
            self.assertIn("out of transaction order", run(altered, 1)["trials"][0]["reasons"][-1])
            altered = copy.deepcopy(export)
            altered["records"][-1]["trial"] = 2
            self.assertIn("boundary markers", run(altered, 1)["trials"][0]["reasons"][-1])
            altered = copy.deepcopy(export)
            altered["records"].pop()
            self.assertIn("outside the decoded capture", run(altered, 1)["trials"][0]["reasons"][-1])
            self.assertIn("does not identify", run({**export, "original_sha256": "0" * 64}, 2))
            self.assertIn("same session", run({**export, "session": "other-boot"}, 2))

            peer_raw.write_bytes(b"")
            empty_capture = {**export, "original_sha256": hashlib.sha256(b"").hexdigest()}
            self.assertIn("original peer capture is empty", run(empty_capture, 2))

            for reused in (board_path, peer_path, board_raw, export_path):
                with self.subTest(reused=reused.name):
                    command[command.index("--peer-raw") + 1] = str(reused)
                    self.assertIn("original peer capture must be a separate file", run(export, 2))


if __name__ == "__main__":
    unittest.main()
