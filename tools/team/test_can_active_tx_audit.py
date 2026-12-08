import csv
import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from can_active_tx_audit import (ATTEMPT_COLUMNS, PEER_COLUMNS, audit)


def frame(sequence=0):
    return bytes.fromhex("52 4d ec 04") + sequence.to_bytes(4, "little")


def snapshot(number, command, running, *, snapshot_id=None, mode=0, **extra):
    return {
        "snapshot": (number if snapshot_id is None else snapshot_id) * 2,
        "command_number": number, "command": command,
        "running": running, "command_status": 0, "mode": mode, **extra,
    }


def board_report(*, sequence=0, outcome=0, link_ack=True):
    ticket = {"generation": 4, "request": 9}
    terminal = {
        "ticket": ticket.copy(), "outcome": outcome, "stop_reason": 0 if link_ack else 2,
        "controller_enqueued": True, "controller_terminal": True, "link_ack": link_ack,
    }
    after = snapshot(
        3, 3, False, snapshot_id=4,
        started_ms=1000, finished_ms=1001, now_ms=1001,
        start_generation=4, mode=0, tx_accepted=1, tx_terminal=1, tx_enqueued=1,
        tx_controller_terminal=1, tx_sent=int(outcome == 0), tx_ack=int(link_ack),
        tx_errors=0, tx_failed=int(outcome == 2), tx_unconfirmed=int(outcome == 3),
        tx_cancelled=int(outcome == 1), tx_fault=0,
        tx_sequence_base=sequence, tx_last_sequence=sequence,
        tx_last_ticket=ticket.copy(), last_tx=terminal,
        can={"state": 2, "last_fault": 0, "generation": 5, "rx_epoch": 2,
             "rx_overrun_events": 0},
    )
    return {
        "schema": "rmec-can-active-tx-report/v1",
        "window": {"start_us": 100, "end_us": 1000},
        "before": snapshot(3, 3, False, snapshot_id=2),
        "after": after,
    }


class ActiveTxAuditTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.analyzer = self.root / "attempts.csv"
        self.peer = self.root / "peer.csv"
        self.board = self.root / "board.json"
        self.raw_analyzer = self.root / "analyzer-original.bin"
        self.raw_peer = self.root / "peer-original.bin"
        self.raw_analyzer.write_bytes(b"raw analyzer capture")
        self.raw_peer.write_bytes(b"raw peer application log")
        self.write_analyzer([("dominant", frame(), 200)])
        self.write_peer([frame()])
        self.write_board(board_report())

    def tearDown(self):
        self.temporary.cleanup()

    def write_analyzer(self, frames):
        with self.analyzer.open("w", encoding="utf-8", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=ATTEMPT_COLUMNS, lineterminator="\n")
            writer.writeheader()
            for index, (ack, data, stamp) in enumerate(frames, start=1):
                writer.writerow({"attempt": index, "elapsed_us": stamp, "can_id": "0x6a0",
                                 "id_format": "standard", "frame_type": "data", "dlc": 8,
                                 "data_hex": data.hex(), "ack_slot": ack})

    def write_peer(self, frames, first_us=200):
        with self.peer.open("w", encoding="utf-8", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=PEER_COLUMNS, lineterminator="\n")
            writer.writeheader()
            for index, data in enumerate(frames, start=1):
                writer.writerow({"elapsed_us": first_us + index * 10, "origin": "peer-adapter-a", "can_id": "0x6a0",
                                 "id_format": "standard", "frame_type": "data", "dlc": len(data),
                                 "data_hex": data.hex()})

    def write_board(self, report):
        self.board.write_text(json.dumps(report), encoding="utf-8")

    def run_audit(self, mode="ack"):
        return audit(self.analyzer, self.peer, self.board, self.raw_analyzer, self.raw_peer,
                     "analyzer=device-a; firmware=fixture-2; export=decoded timestamps us",
                     "peer-adapter-a", mode)

    def test_positive_reconciles_board_terminal_ack_and_peer_receive(self):
        result = self.run_audit()
        self.assertTrue(result["passed"])
        self.assertEqual(result["dominant_ack_slots"], 1)
        self.assertEqual(result["peer_received_frames"], 1)
        self.assertEqual(len(result["inputs"]["analyzer_original"]["sha256"]), 64)

    def test_retransmissions_require_one_dominant_slot_and_one_peer_receive(self):
        self.write_analyzer([("recessive", frame(), 200), ("dominant", frame(), 300)])
        for receive_us in (300, 310):
            with self.subTest(receive_us=receive_us):
                self.write_peer([frame()], first_us=receive_us - 10)
                result = self.run_audit()
                self.assertTrue(result["passed"])
                self.assertEqual(result["analyzer_attempts"], 2)
                self.assertEqual(result["dominant_ack_slots"], 1)

    def test_rejects_peer_receipt_from_before_acknowledged_attempt(self):
        self.write_analyzer([("recessive", frame(), 200), ("dominant", frame(), 300)])
        result = self.run_audit()
        self.assertFalse(result["passed"])
        self.assertIn("peer receive precedes the acknowledged transmit attempt", result["failures"])

    def test_rejects_retransmission_after_acknowledged_attempt(self):
        self.write_analyzer([("dominant", frame(), 200), ("recessive", frame(), 300)])
        result = self.run_audit()
        self.assertFalse(result["passed"])
        self.assertIn("a retransmission appears after the acknowledged attempt", result["failures"])

    def test_rejects_peer_receipt_before_any_attempt(self):
        self.write_analyzer([("recessive", frame(), 250), ("dominant", frame(), 300)])
        result = self.run_audit()
        self.assertFalse(result["passed"])
        self.assertIn("peer receive precedes the first transmit attempt", result["failures"])

    def test_unique_sequence_binds_analyzer_peer_and_board_ticket(self):
        sequence = 0xC0FFEE01
        self.write_analyzer([("dominant", frame(sequence), 200)])
        self.write_peer([frame(sequence)])
        self.write_board(board_report(sequence=sequence))
        result = self.run_audit()
        self.assertTrue(result["passed"])
        self.assertEqual(result["sequence"], sequence)
        self.assertEqual(result["expected"], {"sequence": sequence})
        self.assertEqual(result["raw_decode_binding"]["status"], "MANUAL_REVIEW_REQUIRED")
        self.assertFalse(result["raw_decode_binding"]["verified_by_tool"])

    def test_raw_files_are_hashed_but_decode_provenance_is_manual(self):
        result = self.run_audit()
        self.assertTrue(result["passed"])
        self.assertEqual(result["raw_decode_binding"]["status"], "MANUAL_REVIEW_REQUIRED")
        self.assertFalse(result["raw_decode_binding"]["verified_by_tool"])
        self.assertNotEqual(result["inputs"]["analyzer_original"]["sha256"],
                            result["inputs"]["analyzer_capture"]["sha256"])
        self.assertIn("not automatically verified", result["raw_decode_binding"]["description"])

    def test_rejects_evidence_inputs_referring_to_the_same_file(self):
        with self.assertRaisesRegex(ValueError, "each evidence input must be a separate file"):
            audit(self.analyzer, self.peer, self.board, self.raw_analyzer, self.raw_analyzer,
                  "analyzer-device-a", "peer-adapter-a", "ack")
        analyzer_alias = self.root / "analyzer-alias.bin"
        analyzer_alias.hardlink_to(self.analyzer)
        with self.assertRaisesRegex(ValueError, "each evidence input must be a separate file"):
            audit(self.analyzer, self.peer, self.board, analyzer_alias, self.raw_peer,
                  "analyzer-device-a", "peer-adapter-a", "ack")

    def test_positive_fails_when_each_evidence_plane_disagrees(self):
        self.write_analyzer([("recessive", frame(), 200)])
        result = self.run_audit()
        self.assertFalse(result["passed"])
        self.assertIn("exactly one transmitted attempt must receive a dominant ACK slot", result["failures"])
        self.write_analyzer([("dominant", frame(), 200)])
        self.write_peer([])
        self.assertIn("named peer must receive exactly one matching frame", self.run_audit()["failures"])
        self.write_peer([frame(1)])
        with self.assertRaisesRegex(ValueError, "board report"):
            self.run_audit()
        self.write_peer([frame()])
        self.peer.write_text(self.peer.read_text(encoding="utf-8").replace(
            "peer-adapter-a", "other-adapter"), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "declared peer"):
            self.run_audit()
        self.write_peer([frame()])
        report = board_report(link_ack=False, outcome=2)
        self.write_board(report)
        self.assertIn("board controller terminal does not confirm the active-mode ACK",
                      self.run_audit()["failures"])

    def test_listen_only_negative_control_requires_no_ack_or_peer_receive(self):
        self.write_analyzer([("recessive", frame(), 200), ("recessive", frame(), 300)])
        self.write_peer([])
        for outcome in (1, 2, 3):
            with self.subTest(outcome=outcome):
                self.write_board(board_report(outcome=outcome, link_ack=False))
                result = self.run_audit("listen-only")
                self.assertTrue(result["passed"])
                self.assertEqual(result["dominant_ack_slots"], 0)
                self.assertEqual(result["peer_received_frames"], 0)

    def test_listen_only_rejects_any_ack_or_peer_receive(self):
        self.write_analyzer([("dominant", frame(), 200)])
        self.write_peer([frame()])
        self.write_board(board_report(outcome=3, link_ack=False))
        result = self.run_audit("listen-only")
        self.assertFalse(result["passed"])
        self.assertIn("listen-only control must have no ACK and no peer receive", result["failures"])

    def test_rejects_bad_command_ticket_frame_and_window(self):
        report = board_report()
        report["after"]["last_tx"]["ticket"]["request"] = 10
        self.write_board(report)
        with self.assertRaisesRegex(ValueError, "ticket"):
            self.run_audit()
        report = board_report()
        report["after"]["snapshot"] += 1
        self.write_board(report)
        with self.assertRaisesRegex(ValueError, "being updated"):
            self.run_audit()
        self.write_board(board_report())
        self.write_analyzer([("dominant", frame(1), 200)])
        with self.assertRaisesRegex(ValueError, "board report"):
            self.run_audit()
        self.write_analyzer([("dominant", frame(), 2000)])
        with self.assertRaisesRegex(ValueError, "outside"):
            self.run_audit()

    def test_cli_preserves_provenance_and_returns_failures(self):
        output = self.root / "result.json"
        script = Path(__file__).with_name("can_active_tx_audit.py")
        command = [sys.executable, str(script), "--mode", "ack",
                   "--analyzer", str(self.analyzer), "--peer", str(self.peer), "--board", str(self.board),
                   "--analyzer-original", str(self.raw_analyzer), "--peer-original", str(self.raw_peer),
                   "--analyzer-source", "analyzer-device-a; export=decoded timestamps us",
                   "--peer-name", "peer-adapter-a", "--output", str(output)]
        passed = subprocess.run(command, check=False, capture_output=True, text=True)
        self.assertEqual(passed.returncode, 0, passed.stderr)
        result = json.loads(output.read_text(encoding="utf-8"))
        self.assertTrue(result["passed"])
        self.assertEqual(result["peer"], "peer-adapter-a")
        self.assertEqual(result["inputs"]["peer_original"]["sha256"],
                         hashlib.sha256(self.raw_peer.read_bytes()).hexdigest())
        self.write_analyzer([("recessive", frame(), 200)])
        failed = subprocess.run(command, check=False, capture_output=True, text=True)
        self.assertEqual(failed.returncode, 1)
        self.assertFalse(json.loads(output.read_text(encoding="utf-8"))["passed"])
        input_alias = self.root / "output-alias.json"
        input_alias.hardlink_to(self.board)
        original_board = self.board.read_bytes()
        command[-1] = str(input_alias)
        rejected = subprocess.run(command, check=False, capture_output=True, text=True)
        self.assertEqual(rejected.returncode, 2)
        self.assertIn("output path must not replace an input evidence file", rejected.stderr)
        self.assertEqual(self.board.read_bytes(), original_board)


if __name__ == "__main__":
    unittest.main()
