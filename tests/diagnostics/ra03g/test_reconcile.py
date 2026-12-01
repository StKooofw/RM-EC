import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from reconcile import reconcile, read_snapshot, referee_counts
from replay import byte_hash, crc, referee

# Published vectors from rmec_robot_serial_test.c.
STATE = bytes.fromhex("a5 0d 00 01 8d 01 02 00 00 00 00 00 00 00 00 00 00 50 00 02 75 fa")
POWER = bytes.fromhex("a5 10 00 01 d7 02 02 00 00 00 00 00 00 b4 42 0a 00 00 00 00 00 00 00 8a dc")


def snapshot(polls, *, size=0, hash_value=2166136261):
    return {
        "window": "test-window",
        "sequence_before": (2 * polls) & 0xFFFFFFFF,
        "sequence_after": (2 * polls) & 0xFFFFFFFF,
        "capture": {
            "polls": polls,
            "sampled_ms": 30,
            "dbus": {
                "data_bytes": size,
                "byte_hash": hash_value,
                "gap_events": 0,
                "status": {
                    "state": 2,
                    "run_generation": 1,
                    "rx_generation": 1,
                    "rx_gaps": 0,
                    "rx_known_dropped": 0,
                    "rx_unknown_loss_events": 0,
                },
            },
        },
    }


def decode(record, protocol="dbus"):
    return read_snapshot(json.dumps(record), protocol)


class ReconcileTest(unittest.TestCase):
    def test_hash_continues_from_start_and_poll_and_data_counts_wrap(self):
        start = snapshot(0xFFFFFFFF, size=0xFFFFFFFF, hash_value=int(byte_hash(b"a"), 16))
        end = snapshot(1, size=1, hash_value=0x1A47E90B)  # FNV-1a 32 of b"abc".
        report = reconcile("dbus", b"bc", decode(start), decode(end))
        self.assertEqual(report["result"], "PASS")
        self.assertEqual(report["poll_delta"], 2)
        self.assertEqual(report["observed"]["data_bytes"], 2)

    def test_data_loss_and_hash_mismatches(self):
        start = snapshot(10)
        end = snapshot(11, size=1)
        port = end["capture"]["dbus"]
        port["gap_events"] = 1
        port["status"].update(rx_generation=2, rx_gaps=1, rx_known_dropped=1, rx_unknown_loss_events=1)
        report = reconcile("dbus", b"ab", decode(start), decode(end))
        self.assertEqual(report["result"], "FAIL")
        self.assertEqual(set(report["mismatches"]), {
            "data_bytes", "fnv1a32", "gap_events", "rx_gaps", "rx_known_dropped",
            "rx_unknown_loss_events", "RX generation",
        })
        self.assertEqual(report["observed"]["rx_known_dropped"], 1)
        self.assertEqual(report["observed"]["rx_unknown_loss_events"], 1)

    def test_stale_reversed_or_restarted_pair(self):
        start = decode(snapshot(10))
        with self.assertRaisesRegex(ValueError, "did not advance"):
            reconcile("dbus", b"a", start, start)
        with self.assertRaisesRegex(ValueError, "out of order"):
            reconcile("dbus", b"a", start, decode(snapshot(9)))
        end = snapshot(11)
        end["capture"]["dbus"]["status"]["run_generation"] = 2
        with self.assertRaisesRegex(ValueError, "run generation changed"):
            reconcile("dbus", b"a", start, decode(end))

    def test_unstable_or_invalid_snapshot_fields(self):
        record = snapshot(10)
        for start, end in ((20, 22), (21, 21), (22, 22)):
            with self.subTest(start=start, end=end):
                record.update(sequence_before=start, sequence_after=end)
                with self.assertRaisesRegex(ValueError, "sequence"):
                    decode(record)
        record = snapshot(10, size=True)
        with self.assertRaisesRegex(ValueError, "unsigned 32-bit"):
            decode(record)

    def test_referee_real_parser_vectors_and_synthetic_replay(self):
        self.assertEqual(referee_counts(STATE + POWER + referee(42)), {
            "referee_state_frames": 2, "referee_power_frames": 1,
        })

    def test_referee_parser_timeout_with_matching_bytes_and_frames(self):
        # rmec_referee_feed probe: valid untracked command 0x0001, then STATE.
        # A 30 ms gap after byte 2 adds one rejection. Accepted counts stay 1/0.
        data = bytes.fromhex("a5 01 00 00 68 01 00 00 ca 2f") + STATE
        for before, after, rejected in ((0, 0, 0), (0, 1, 1), (0xFFFFFFFF, 0, 1)):
            with self.subTest(before=before, after=after):
                start = snapshot(10)
                end = snapshot(11, size=32, hash_value=3060680503)
                for record, state, count in ((start, 0, before), (end, 1, after)):
                    capture = record["capture"]
                    capture["referee"] = capture.pop("dbus")
                    capture.update(referee_state_frames=state, referee_power_frames=0,
                                   referee_parser_rejected=count)
                report = reconcile("referee", data, decode(start, "referee"), decode(end, "referee"))
                self.assertEqual(report["expected"]["referee_parser_rejected"], 0)
                self.assertEqual(report["observed"]["referee_parser_rejected"], rejected)
                self.assertEqual(report["result"], "FAIL" if rejected else "PASS")
                self.assertEqual(report["mismatches"], ["referee_parser_rejected"] if rejected else [])

    def test_referee_truncation_and_crc_and_power(self):
        with self.assertRaisesRegex(ValueError, "truncated referee frame"):
            referee_counts(STATE[:-1])
        with self.assertRaisesRegex(ValueError, "truncated referee header"):
            referee_counts(STATE + POWER[:4])
        with self.assertRaisesRegex(ValueError, "invalid referee header"):
            referee_counts(bytes([0]) + STATE[1:])
        with self.assertRaisesRegex(ValueError, "invalid referee frame CRC"):
            referee_counts(STATE[:-1] + bytes([STATE[-1] ^ 1]))
        body = POWER[:11] + bytes.fromhex("00 00 c0 7f") + POWER[15:-2]
        with self.assertRaisesRegex(ValueError, "invalid referee power"):
            referee_counts(body + crc(body, 0xFFFF, 0x8408).to_bytes(2, "little"))

    def test_referee_cli_reports_provenance_and_exit_codes(self):
        data = STATE + POWER
        start = snapshot(10)
        end = snapshot(11, size=len(data), hash_value=int(byte_hash(data), 16))
        for record, count in ((start, 0), (end, 1)):
            capture = record["capture"]
            capture["referee"] = capture.pop("dbus")
            capture.update(referee_state_frames=count, referee_power_frames=count, referee_parser_rejected=0)
        with tempfile.TemporaryDirectory() as directory:
            raw, first, last = (Path(directory) / name for name in ("wire.bin", "start.json", "end.json"))
            raw.write_bytes(data)
            first.write_text(json.dumps(start), encoding="utf-8")
            last.write_text(json.dumps(end), encoding="utf-8")
            command = [sys.executable, str(Path(__file__).with_name("reconcile.py")),
                       "referee", str(raw), str(first), str(last), "--source", "synthetic-replay"]
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            report = json.loads(result.stdout)
            self.assertEqual(report["source"], "synthetic-replay")
            self.assertEqual(report["inputs"]["raw"]["sha256"], hashlib.sha256(data).hexdigest())
            self.assertEqual(report["expected"]["referee_power_frames"], 1)
            end["capture"]["referee_power_frames"] = 0
            last.write_text(json.dumps(end), encoding="utf-8")
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, result.stderr)
            self.assertEqual(json.loads(result.stdout)["mismatches"], ["referee_power_frames"])
            del end["capture"]["referee_parser_rejected"]
            last.write_text(json.dumps(end), encoding="utf-8")
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 2, result.stderr)
            report = json.loads(result.stdout)
            self.assertEqual(report["result"], "INVALID")
            self.assertIn("referee_parser_rejected", report["error"])
            last.write_text("{", encoding="utf-8")
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 2, result.stderr)
            self.assertEqual(json.loads(result.stdout)["result"], "INVALID")
