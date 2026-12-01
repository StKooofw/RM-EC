import csv
import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from can_silent_audit import FRAME_COLUMNS, audit


def frame(elapsed_us, can_id, sequence=None, *, id_format="standard", frame_type="data", data_hex=None):
    if data_hex is None:
        data_hex = "" if sequence is None else "524dec04" + sequence.to_bytes(4, "little").hex()
    return {
        "elapsed_us": elapsed_us,
        "origin": "peer-a",
        "id_format": id_format,
        "frame_type": frame_type,
        "can_id": f"0x{can_id:x}",
        "dlc": len(data_hex) // 2 if frame_type == "data" else 0,
        "data_hex": data_hex,
    }


def snapshot(snapshot_id, **values):
    return {
        "snapshot": snapshot_id,
        "command_number": 7,
        "command": 1,
        "running": False,
        "command_status": 0,
        "mode": 0,
        "rx_probe": 0,
        "rx_peer": 0,
        "rx_unexpected": 0,
        "rx_bad_payload": 0,
        "rx_out_of_order": 0,
        "rx_hardware_errors": 0,
        "rx_resync_steps": 0,
        "rx_budget_hits": 0,
        "tx_accepted": 0,
        "rx_last_sequence": 0,
        "can": {"state": 2, "generation": 3, "rx_epoch": 4, "rx_overrun_events": 0},
        **values,
    }


class CanSilentAuditTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.capture = self.root / "peer.csv"
        self.original = self.root / "peer-original.log"
        self.report = self.root / "report.json"
        self.original.write_bytes(b"unaltered raw capture fixture\n")
        self.frames = [
            frame(10, 0x6A0, 9),
            frame(20, 0x6A1, 10),
            frame(30, 0x6A2, 11),
            frame(40, 0x6A0, 12, id_format="extended"),
            frame(50, 0x6A1, frame_type="remote"),
            frame(60, 0x6A0, data_hex="0000000000000000"),
            frame(70, 0x6A1, 11),
            frame(80, 0x6A0, 13),
        ]
        self.write_capture()
        self.write_report(
            after=snapshot(
                4,
                rx_probe=3,
                rx_peer=2,
                rx_bad_payload=1,
                rx_out_of_order=1,
                rx_last_sequence=13,
            )
        )

    def tearDown(self):
        self.temporary.cleanup()

    def write_capture(self):
        with self.capture.open("w", encoding="utf-8", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=FRAME_COLUMNS, lineterminator="\n")
            writer.writeheader()
            writer.writerows(self.frames)

    def write_report(self, *, after=None, before=None, window=None):
        document = {
            "schema": "rmec-can-silent-report-window/v1",
            "window": window or {"start_us": 0, "end_us": 100},
            "before": before or snapshot(2),
            "after": after or snapshot(4),
        }
        self.report.write_text(json.dumps(document), encoding="utf-8")

    def run_audit(self):
        return audit(
            self.capture,
            self.report,
            self.original,
            "adapter=peer-a; firmware=fixture-1; export=canonical CSV",
            "peer-a",
        )

    def test_reconciles_selected_frames_filter_samples_and_report_deltas(self):
        result = self.run_audit()
        self.assertTrue(result["passed"])
        self.assertEqual(result["capture_frames"], 8)
        self.assertEqual(result["frames_expected_to_be_filtered"], 3)
        self.assertTrue(result["complete_filter_coverage"])
        self.assertEqual(result["filter_category_frames"], {
            "accepted_probe_standard_data": 3,
            "accepted_peer_standard_data": 2,
            "rejected_nonmatching_standard_data": 1,
            "rejected_same_id_extended_data": 1,
            "rejected_same_id_standard_remote": 1,
            "rejected_same_id_extended_remote": 0,
        })
        self.assertEqual(result["expected"]["rx_probe"], 3)
        self.assertEqual(result["expected"]["rx_peer"], 2)
        self.assertEqual(result["expected"]["rx_bad_payload"], 1)
        self.assertEqual(result["expected"]["rx_out_of_order"], 1)
        self.assertEqual(result["health_error_deltas"]["rx_overrun_events"], 0)
        self.assertEqual(len(result["inputs"]["original_capture"]["sha256"]), 64)
        self.assertIn("ACK-slot state", result["limits"][1])

    def test_rejects_counter_delta_mismatch(self):
        self.write_report(after=snapshot(4, rx_probe=2, rx_peer=2, rx_bad_payload=1,
                                         rx_out_of_order=1, rx_last_sequence=13))
        result = self.run_audit()
        self.assertFalse(result["passed"])
        self.assertEqual(result["mismatches"]["rx_probe"], {"expected": 3, "observed": 2})

    def test_reports_overrun_and_hardware_error_deltas(self):
        after = snapshot(4, rx_probe=3, rx_peer=2, rx_bad_payload=1,
                         rx_out_of_order=1, rx_hardware_errors=1, rx_last_sequence=13)
        after["can"]["rx_overrun_events"] = 1
        after["can"]["rx_epoch"] = 5
        self.write_report(after=after)
        result = self.run_audit()
        self.assertFalse(result["passed"])
        self.assertEqual(result["health_errors"], {
            "rx_hardware_errors": 1,
            "rx_overrun_events": 1,
            "rx_epoch_changed": {"before": 4, "after": 5},
        })

    def test_rejects_bad_payload_count_and_actual_unexpected_rx(self):
        self.write_report(after=snapshot(4, rx_probe=3, rx_peer=2, rx_unexpected=1,
                                         rx_bad_payload=0, rx_out_of_order=1, rx_last_sequence=13))
        result = self.run_audit()
        self.assertFalse(result["passed"])
        self.assertIn("rx_unexpected", result["mismatches"])
        self.assertIn("rx_bad_payload", result["mismatches"])

    def test_rejects_command_or_snapshot_that_cannot_support_audit(self):
        self.write_report(before=snapshot(3))
        with self.assertRaisesRegex(ValueError, "being updated"):
            self.run_audit()
        self.write_report(before=snapshot(2, command=2))
        with self.assertRaisesRegex(ValueError, "completed command 1"):
            self.run_audit()

    def test_requires_positive_window_and_at_least_one_frame(self):
        self.write_report(window={"start_us": 10, "end_us": 10})
        with self.assertRaisesRegex(ValueError, "positive duration"):
            self.run_audit()
        self.write_report()
        self.frames = []
        self.write_capture()
        with self.assertRaisesRegex(ValueError, "at least one observed"):
            self.run_audit()

    def test_separates_aggregate_match_from_complete_filter_coverage(self):
        self.frames = [frame(10, 0x6A0, 9), frame(20, 0x6A1, 10)]
        self.write_capture()
        self.write_report(after=snapshot(4, rx_probe=1, rx_peer=1, rx_last_sequence=10))
        result = self.run_audit()
        self.assertTrue(result["aggregate_counters_match"])
        self.assertFalse(result["complete_filter_coverage"])
        self.assertFalse(result["passed"])
        self.assertEqual(result["missing_filter_categories"], [
            "rejected_nonmatching_standard_data",
            "rejected_same_id_extended_data",
            "rejected_same_id_standard_remote",
        ])

    def test_extended_remote_cannot_replace_extended_data_filter_sample(self):
        self.frames[3] = frame(40, 0x6A0, frame_type="remote", id_format="extended")
        self.write_capture()
        result = self.run_audit()
        self.assertTrue(result["aggregate_counters_match"])
        self.assertFalse(result["complete_filter_coverage"])
        self.assertFalse(result["passed"])
        self.assertEqual(result["filter_category_frames"]["rejected_same_id_extended_data"], 0)
        self.assertEqual(result["filter_category_frames"]["rejected_same_id_extended_remote"], 1)
        self.assertIn("rejected_same_id_extended_data", result["missing_filter_categories"])

    def test_requires_baseline_before_first_valid_rx_of_command(self):
        before = snapshot(2, rx_probe=1, rx_last_sequence=17)
        after = snapshot(4, rx_probe=4, rx_peer=2, rx_bad_payload=1,
                         rx_out_of_order=1, rx_last_sequence=13)
        self.write_report(before=before, after=after)
        with self.assertRaisesRegex(ValueError, "before its first valid RX"):
            self.run_audit()

    def test_rejects_capture_rows_outside_window_or_from_wrong_peer(self):
        self.write_report(window={"start_us": 15, "end_us": 100})
        with self.assertRaisesRegex(ValueError, "outside"):
            self.run_audit()
        self.frames[0]["origin"] = "different-peer"
        self.write_capture()
        self.write_report()
        with self.assertRaisesRegex(ValueError, "not from declared peer"):
            self.run_audit()

    def test_command_line_writes_hashed_result_and_returns_failure_on_mismatch(self):
        output = self.root / "audit.json"
        script = Path(__file__).with_name("can_silent_audit.py")
        command = [
            sys.executable, str(script),
            "--original", str(self.original),
            "--capture", str(self.capture),
            "--report", str(self.report),
            "--source-declaration", "peer-a capture export",
            "--peer", "peer-a",
            "--output", str(output),
        ]
        passed = subprocess.run(command, check=False, capture_output=True, text=True)
        self.assertEqual(passed.returncode, 0, passed.stderr)
        result = json.loads(output.read_text(encoding="utf-8"))
        self.assertTrue(result["aggregate_counters_match"])
        self.assertTrue(result["complete_filter_coverage"])
        self.assertEqual(result["mismatches"], {})
        self.assertEqual(result["inputs"]["original_capture"]["sha256"],
                         hashlib.sha256(self.original.read_bytes()).hexdigest())
        self.assertEqual(result["source_declaration"], "peer-a capture export")

        self.write_report(after=snapshot(
            4,
            rx_probe=3,
            rx_peer=2,
            rx_bad_payload=1,
            rx_out_of_order=1,
            rx_last_sequence=14,
        ))
        sequence_mismatch = subprocess.run(command, check=False, capture_output=True, text=True)
        self.assertEqual(sequence_mismatch.returncode, 1)
        sequence_result = json.loads(output.read_text(encoding="utf-8"))
        self.assertFalse(sequence_result["aggregate_counters_match"])
        self.assertTrue(sequence_result["complete_filter_coverage"])
        self.assertEqual(sequence_result["mismatches"]["rx_last_sequence"],
                         {"expected": 13, "observed": 14})

        self.write_report(after=snapshot(4, rx_probe=2, rx_peer=2, rx_bad_payload=1,
                                         rx_out_of_order=1, rx_last_sequence=13))
        failed = subprocess.run(command, check=False, capture_output=True, text=True)
        self.assertEqual(failed.returncode, 1)
        self.assertFalse(json.loads(output.read_text(encoding="utf-8"))["passed"])


if __name__ == "__main__":
    unittest.main()
