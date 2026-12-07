import csv
import json
import tempfile
import unittest
from pathlib import Path

from can_active_tx_audit import sha256_file
from robot_can_recovery_audit import COLUMNS, audit


class RecoveryAuditTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = Path(directory.name)
        self.manifest, self.image, self.capture, self.raw, self.markers, self.raw_markers = (
            root / name for name in ("manifest.json", "fw.hex", "bus.csv", "raw.bus",
                                    "markers.json", "clock.log")
        )
        self.image.write_bytes(b"synthetic firmware identity")
        self.raw.write_bytes(b"synthetic CAN evidence")
        self.raw_markers.write_bytes(b"synthetic clock evidence")
        checksum = sha256_file(self.image)
        self.profile = {
            "board": "board_c", "config": "Debug", "target": "rmec_board_c_rtos_robot",
            "mode": "isolated",
            "effective": "RMEC_CAN_BENCH_ACTIVE;RMEC_ROBOT_FIXTURE;RMEC_WHEELED_ROBOT",
            "assets": {".hex": {"name": "fw.hex", "sha256": checksum}},
        }
        self.manifest.write_text(json.dumps({
            "source": "a" * 40, "profiles": {"fixture": self.profile},
            "sha256": {"fw.hex": checksum},
        }), encoding="utf-8")
        self.times = {
            "schema": "rmec-robot-can-recovery-markers/v1", "trial": "synthetic",
            "hex_sha256": checksum, "capture_start_us": 0, "capture_end_us": 100,
            "withdrawal_earliest_us": 20, "withdrawal_latest_us": 25,
            "rearm_earliest_us": 70, "rearm_latest_us": 75,
        }
        self.rows = [
            (10, "0x200", True, "dominant"), (11, "0x1ff", True, "dominant"),
            (40, "0x200", False, "dominant"), (41, "0x1ff", False, "dominant"),
            (90, "0x200", True, "dominant"), (91, "0x1ff", True, "dominant"),
        ]
        self.ack_times = {}

    def run_audit(self):
        self.markers.write_text(json.dumps(self.times), encoding="utf-8")
        with self.capture.open("w", newline="", encoding="utf-8") as stream:
            writer = csv.writer(stream)
            writer.writerow(COLUMNS)
            for attempt, (stamp, group, nonzero, ack) in enumerate(sorted(self.rows), 1):
                writer.writerow((attempt, stamp, group, "standard", "data", 8,
                                 "0000000000000001" if nonzero else "00" * 8, ack,
                                 self.ack_times.get(stamp, stamp + 1)))
        return audit(self.manifest, "fixture", self.image, self.capture, self.raw,
                     self.markers, self.raw_markers)

    def test_both_groups_and_manual_review_boundary(self):
        result = self.run_audit()
        self.assertTrue(result["passed"])
        self.assertEqual(result["groups"]["0x1ff"]["inhibited_acked_zero"], [4])
        self.assertEqual(result["individual_cancellation"], "UNKNOWN")
        self.assertEqual(result["raw_decode_and_clock_review"], "MANUAL_REVIEW_REQUIRED")
        self.assertEqual(result["evidence"]["raw_analyzer"]["sha256"], sha256_file(self.raw))

    def test_nonzero_attempts_at_markers_or_inside_even_without_ack(self):
        for stamp in (20, 25, 50, 70, 75):
            with self.subTest(stamp=stamp):
                self.rows.append((stamp, "0x200", True, "recessive"))
                result = self.run_audit()
                self.assertFalse(result["passed"])
                self.assertEqual(len(result["groups"]["0x200"]["prohibited_nonzero"]), 1)
                self.rows.pop()

    def test_zero_on_uncertain_boundary_or_missing_ack_does_not_qualify(self):
        for stamp, ack in ((25, "dominant"), (70, "dominant"), (41, "recessive")):
            with self.subTest(stamp=stamp, ack=ack):
                self.rows[3] = (stamp, "0x1ff", False, ack)
                self.assertIn("0x1ff: missing acknowledged inhibited zero frame",
                              self.run_audit()["failures"])

    def test_ack_must_precede_rearm_even_when_zero_started_earlier(self):
        for ack in (70, 71):
            with self.subTest(ack=ack):
                self.ack_times[41] = ack
                result = self.run_audit()
                self.assertEqual(result["groups"]["0x1ff"]["inhibited_acked_zero"], [])
                self.assertFalse(result["passed"])

    def test_invalid_ack_timestamps(self):
        self.ack_times[41] = 41
        with self.assertRaisesRegex(ValueError, "must follow the frame start"):
            self.run_audit()
        self.ack_times[41] = 101
        with self.assertRaisesRegex(ValueError, "outside the declared capture"):
            self.run_audit()

    def test_rejects_wrong_image_and_marker_binding(self):
        self.times["hex_sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "markers are not bound"):
            self.run_audit()
        self.image.write_bytes(b"other firmware")
        with self.assertRaisesRegex(ValueError, "HEX digest differs"):
            self.run_audit()

    def test_invalid_capture_and_alias(self):
        self.rows.append((101, "0x200", False, "dominant"))
        with self.assertRaisesRegex(ValueError, "outside the declared capture"):
            self.run_audit()
        self.raw_markers = self.raw
        with self.assertRaisesRegex(ValueError, "separate files"):
            self.run_audit()

    def test_rejects_overlapping_markers(self):
        self.times["rearm_earliest_us"] = 25
        with self.assertRaisesRegex(ValueError, "overlapping"):
            self.run_audit()


if __name__ == "__main__":
    unittest.main()
