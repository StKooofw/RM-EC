import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from capture_snapshot import capture_snapshot
from reconcile import MC02_THROUGHPUT_FRAMES, reconcile, read_snapshot, recovery, referee_counts, throughput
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


def line_timing(baud, decoded, *, board="dmmc02"):
    return {
        "board": board, "window": "test-window", "trial_id": "test-physical-trial",
        "decoded_sha256": "decoded", "capture_sha256": "capture",
        "sample_rate_hz": 20 * baud, "first_start_sample": 100, "last_stop_end_sample": 100 + decoded * 200,
        "baud_start_sample": 100, "baud_end_sample": 300, "baud_bits": 10,
    }


def check_throughput(profile, timing, data, size, *, frames=0, result="PASS",
                     start_ms=100, end_ms=60100):
    start_snapshot = {"window": "test-window", "trial_id": "test-physical-trial",
                      "sampled_ms": start_ms}
    end_snapshot = {"window": "test-window", "trial_id": "test-physical-trial",
                    "sampled_ms": end_ms}
    start_bytes = json.dumps(start_snapshot).encode()
    end_bytes = json.dumps(end_snapshot).encode()
    inputs = {
        "raw": {"sha256": "decoded"},
        "line_samples": {"sha256": "capture"},
        "start": {"sha256": hashlib.sha256(start_bytes).hexdigest()},
        "end": {"sha256": hashlib.sha256(end_bytes).hexdigest()},
    }
    timing = {
        **timing,
        "start_snapshot_sha256": inputs["start"]["sha256"],
        "end_snapshot_sha256": inputs["end"]["sha256"],
    }
    report = {
        "result": result, "snapshots": {"start": start_snapshot, "end": end_snapshot},
        "expected": {"data_bytes": size, "referee_state_frames": frames},
    }
    return throughput(profile, timing, inputs, report, data)


class CaptureSnapshotTest(unittest.TestCase):
    @staticmethod
    def probe(polls, protocol):
        fixture = snapshot(polls)["capture"]
        port = fixture.pop("dbus")
        port.update(idle_events=0, last_data_ms=0, last_gap_ms=0, last_gap_generation=0)
        port["status"].update(rx_high_water=0, fault_status=0, last_gap_reasons=0,
                              gap_counts=dict(overrun=0, framing=0, noise=0, parity=0,
                                              overflow=0, ambiguous=0, hardware=0))
        fixture.update(max_poll_interval_ms=3, hold_start_ms=0, hold_end_ms=0)
        fixture[protocol] = port
        fixture["input"] = {"drain_limit_hits": 0, f"{protocol}_start": 0,
                            f"{protocol}_recovery": dict(attempts=0, restarts=0, fault=0, last_result=0)}
        if protocol == "dbus":
            fixture.update(dbus_frames=0, dbus_last_frame_ms=0, dbus_used_generation=0)
        else:
            fixture.update(referee_state_frames=3, referee_power_frames=4,
                           referee_last_frame_ms=28, referee_parser_rejected=1)
        return fixture

    def test_export_is_accepted_by_reconciler(self):
        for protocol in ("dbus", "referee"):
            with self.subTest(protocol=protocol):
                fixture = self.probe(0x80000000, protocol)
                values = {"ra03g_capture_sequence": 0, "ra03g_capture": fixture}
                result = capture_snapshot(values.__getitem__, protocol, "trial-1", "window-1")
                self.assertEqual(result["capture"], fixture)
                decoded = read_snapshot(json.dumps(result), protocol, require_trial=True)
                self.assertEqual(decoded["polls"], 0x80000000)
                self.assertEqual(decoded["run_generation"], 1)
                self.assertEqual(decoded["trial_id"], "trial-1")
                self.assertEqual(decoded["window"], "window-1")
                if protocol == "referee":
                    self.assertEqual(decoded["referee_state_frames"], 3)
                    self.assertEqual(decoded["referee_power_frames"], 4)
                    self.assertEqual(decoded["referee_parser_rejected"], 1)

    def test_export_retains_metrics_required_by_the_field_matrix(self):
        fixture = snapshot(2)["capture"]
        fixture.update(max_poll_interval_ms=61, hold_start_ms=0xFFFFFFF0, hold_end_ms=44,
                       dbus_frames=7, dbus_last_frame_ms=20, dbus_used_generation=3)
        fixture["input"] = dict(drain_limit_hits=4, dbus_start=0,
                                dbus_recovery=dict(attempts=3, restarts=1, fault=7, last_result=0))
        fixture["dbus"].update(idle_events=8, last_data_ms=24, last_gap_ms=18,
                               last_gap_generation=3)
        fixture["dbus"]["status"].update(
            rx_high_water=63, fault_status=0, last_gap_reasons=16,
            gap_counts=dict(overrun=1, framing=2, noise=3, parity=4, overflow=5,
                            ambiguous=6, hardware=7),
        )
        values = {"ra03g_capture_sequence": 4, "ra03g_capture": fixture}
        result = capture_snapshot(values.__getitem__, "dbus", "trial-1", "window-1")
        self.assertEqual(result["capture"], fixture)
        self.assertEqual(read_snapshot(json.dumps(result), "dbus")["polls"], 2)

    def test_odd_changed_and_inconsistent_sequences_are_rejected(self):
        fixture = self.probe(2, "dbus")
        for before, after in ((3, 3), (4, 6), (6, 6)):
            with self.subTest(before=before, after=after):
                values = iter((before, fixture, after))
                with self.assertRaisesRegex(ValueError, "resume and retry"):
                    capture_snapshot(lambda _: next(values), "dbus", "trial-1", "window-1")


class ReconcileTest(unittest.TestCase):
    def test_recovery_same_run_wrap_and_a_clean_post_gap_window(self):
        before, start, end = snapshot(0xFFFFFFFF), snapshot(1), snapshot(
            2, size=1, hash_value=int(byte_hash(b"a"), 16),
        )
        for record, tick, rx, gaps in ((before, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF),
                                       (start, 1, 0, 0), (end, 3, 0, 0)):
            record["trial_id"] = "test-recovery"
            capture = record["capture"]
            capture["sampled_ms"] = tick
            capture["dbus"]["gap_events"] = gaps
            capture["dbus"]["status"].update(rx_generation=rx, rx_gaps=gaps)
        decoded = [read_snapshot(json.dumps(record), "dbus", require_trial=True)
                   for record in (before, start, end)]
        report = recovery(decoded[0], reconcile("dbus", b"a", *decoded[1:]))
        self.assertEqual(report["calculation_result"], "PASS")
        self.assertEqual(report["loss_deltas"]["rx_gaps"], 1)
        self.assertEqual(report["transition"], "same-run-gap")
        self.assertEqual(report["rx_generation_delta"], 1)
        missing_gap = {**decoded[0], "gap_events": 0}
        self.assertEqual(recovery(missing_gap, reconcile("dbus", b"a", *decoded[1:]))["calculation_result"], "FAIL")
        wrap_losses = {**decoded[0], "rx_known_dropped": 0xFFFFFFFF, "rx_unknown_loss_events": 0xFFFFFFFF}
        report = recovery(wrap_losses, reconcile("dbus", b"a", *decoded[1:]))
        self.assertEqual(report["calculation_result"], "PASS")
        self.assertEqual(report["loss_deltas"]["rx_known_dropped"], 1)
        self.assertEqual(report["loss_deltas"]["rx_unknown_loss_events"], 1)
        impossible_losses = {**decoded[0], "rx_known_dropped": 1, "rx_unknown_loss_events": 0xFFFFFFFE}
        report = recovery(impossible_losses, reconcile("dbus", b"a", *decoded[1:]))
        self.assertEqual(report["calculation_result"], "FAIL")
        self.assertEqual(report["failures"], [
            "unknown loss events exceed the number of driver GAPs",
            "known dropped byte count is out of order or exceeds the recovery window range",
        ])

    def test_fault_restart_cli_requires_new_generation_and_new_bytes(self):
        before, start, end = snapshot(10), snapshot(11), snapshot(
            12, size=1, hash_value=int(byte_hash(b"a"), 16),
        )
        for record, tick, state, generation, gaps in ((before, 30, 3, 1, 8), (start, 130, 2, 2, 0),
                                                       (end, 134, 2, 2, 0)):
            record["trial_id"] = "test-recovery"
            record["capture"]["sampled_ms"] = tick
            record["capture"]["dbus"]["status"].update(
                state=state, run_generation=generation, rx_generation=generation, rx_gaps=gaps,
            )
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            paths = {name: base / name for name in ("before", "start", "end", "wire", "capture")}
            paths["wire"].write_bytes(b"a")
            paths["capture"].write_bytes(b"fixture capture")
            for name, record in (("before", before), ("start", start), ("end", end)):
                paths[name].write_text(json.dumps(record), encoding="utf-8")
            command = [
                sys.executable, str(Path(__file__).with_name("reconcile.py")), "dbus",
                str(paths["wire"]), str(paths["start"]), str(paths["end"]),
                "--source", "line-capture", "--recovery-from", str(paths["before"]),
                "--line-samples", str(paths["capture"]),
            ]

            def run(code):
                result = subprocess.run(command, capture_output=True, text=True, check=False)
                self.assertEqual(result.returncode, code, result.stderr or result.stdout)
                return json.loads(result.stdout)

            report = run(3)
            self.assertEqual(report["result"], "HARDWARE_VERIFICATION_PENDING")
            self.assertEqual(report["recovery"]["transition"], "fault-restart")
            self.assertIsNone(report["recovery"]["loss_deltas"])
            self.assertEqual(report["evidence_binding"]["artifacts"]["recovery_from"],
                             hashlib.sha256(paths["before"].read_bytes()).hexdigest())
            original_index = command.index("--line-samples") + 1
            command[original_index] = str(paths["wire"])
            self.assertIn("original analyzer capture must be separate", run(2)["error"])
            command[original_index] = str(paths["capture"])
            paths["capture"].write_bytes(paths["wire"].read_bytes())
            self.assertIn("original analyzer capture must be separate", run(2)["error"])
            paths["capture"].write_bytes(b"fixture capture")
            paths["wire"].write_bytes(b"b")
            self.assertIn("post-recovery bytes did not reconcile in a stable RUNNING window",
                          run(1)["recovery"]["failures"])
            paths["wire"].write_bytes(b"a")
            before["capture"]["dbus"]["status"]["run_generation"] = 0
            paths["before"].write_text(json.dumps(before), encoding="utf-8")
            self.assertIn("RX generation must advance at least once per UART restart",
                          run(1)["recovery"]["failures"])
            before["capture"]["dbus"]["status"]["run_generation"] = 1
            before["capture"]["dbus"]["status"]["state"] = 2
            paths["before"].write_text(json.dumps(before), encoding="utf-8")
            self.assertIn("restart requires a prior FAULTED snapshot",
                          run(1)["recovery"]["failures"])
            before["capture"]["sampled_ms"] = 130
            paths["before"].write_text(json.dumps(before), encoding="utf-8")
            self.assertIn("sample time must advance", run(2)["error"])
            before["trial_id"] = "other-trial"
            paths["before"].write_text(json.dumps(before), encoding="utf-8")
            self.assertIn("same trial and window", run(2)["error"])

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
            self.assertNotIn("trial_id", report["snapshots"]["start"])
            self.assertNotIn("evidence_binding", report)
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

    def test_115200_throughput_separates_duration_rate_and_byte_failures(self):
        size = 691200
        profile = "referee-115200"
        timing = line_timing(115200, size, board="board_c")
        passed = check_throughput(profile, timing, b"", size)
        self.assertEqual(passed["calculation_result"], "PASS")
        self.assertEqual(passed["activity_seconds"], 60)
        self.assertEqual(passed["bytes_per_second"], 11520)
        self.assertEqual(check_throughput(profile, timing, b"", size, result="FAIL")["failures"],
                         ["stable byte and frame reconciliation failed"])
        gapped = {**timing, "last_stop_end_sample": 100 + size * 300}
        self.assertEqual(check_throughput(profile, gapped, b"", size, end_ms=90100)["failures"],
                         ["effective 8N1 throughput outside tolerance"])
        wrong_baud = {**timing, "baud_end_sample": 310}
        self.assertEqual(check_throughput(profile, wrong_baud, b"", size)["failures"],
                         ["measured baud outside tolerance"])
        short = line_timing(115200, size - 1)
        self.assertEqual(check_throughput(profile, short, b"", size - 1)["failures"],
                         ["115200 workload shorter than 60 s or smaller than 691200 bytes"])

    def test_throughput_requires_board_time_to_cover_line_activity(self):
        size = 691200
        profile = "referee-115200"
        timing = line_timing(115200, size)
        for end_ms in (100, 99, 100 + (1 << 31)):
            with self.subTest(end_ms=end_ms):
                with self.assertRaisesRegex(ValueError, "board sample time"):
                    check_throughput(profile, timing, b"", size, end_ms=end_ms)
        insufficient = check_throughput(profile, timing, b"", size, end_ms=58897)
        self.assertEqual(insufficient["failures"], ["board snapshots do not cover the line activity interval"])
        at_tolerance = check_throughput(profile, timing, b"", size, end_ms=58898)
        self.assertEqual(at_tolerance["calculation_result"], "PASS")
        wrapped = check_throughput(profile, timing, b"", size, start_ms=0xFFFFFF00, end_ms=59744)
        self.assertEqual(wrapped["calculation_result"], "PASS")
        self.assertEqual(wrapped["board_window_ms"], 60000)

    def test_921600_throughput_checks_board_workload_and_sequence(self):
        profile = "mc02-referee-921600"
        frames = MC02_THROUGHPUT_FRAMES
        cycle = b"".join(referee(index) for index in range(256))
        data = (cycle * (frames // 256 + 1))[:frames * 22]
        timing = line_timing(921600, len(data))
        report = check_throughput(profile, timing, data, len(data), frames=frames)
        self.assertEqual(report["calculation_result"], "PASS")
        self.assertAlmostEqual(report["activity_seconds"], 60, places=3)
        self.assertEqual(report["bytes_per_second"], 92160)
        with self.assertRaisesRegex(ValueError, "unsupported board"):
            check_throughput(profile, {**timing, "board": "board_c"}, data, len(data), frames=frames)
        wrong_frames = check_throughput(profile, timing, data, len(data), frames=frames - 1)
        self.assertIn("921600 workload must contain 251345 state frames of 22 bytes", wrong_frames["failures"])
        duplicated = data[:22] + data[:22] + data[44:]
        wrong_sequence = check_throughput(profile, timing, duplicated, len(data), frames=frames)
        self.assertEqual(wrong_sequence["failures"], ["921600 state frames must follow the replay sequence from zero"])

    def test_throughput_cli_reports_pending_and_rejects_invalid_evidence(self):
        frames = 31419
        data = b"".join(referee(sequence) for sequence in range(frames))
        start = snapshot(10)
        end = snapshot(11, size=len(data), hash_value=int(byte_hash(data), 16))
        for record, count in ((start, 0), (end, frames)):
            record["trial_id"] = "test-physical-trial"
            capture = record["capture"]
            capture["referee"] = capture.pop("dbus")
            capture["sampled_ms"] += 60002 if count else 0
            capture.update(referee_state_frames=count, referee_power_frames=0, referee_parser_rejected=0)
        with tempfile.TemporaryDirectory() as directory:
            raw, first, last, timing, original = (Path(directory) / name for name in (
                "wire.bin", "start.json", "end.json", "timing.json", "original.capture",
            ))
            samples = b"fixture analyzer sample file"
            raw.write_bytes(data)
            original.write_bytes(samples)
            first.write_text(json.dumps(start), encoding="utf-8")
            last.write_text(json.dumps(end), encoding="utf-8")
            record = line_timing(115200, len(data))
            record.update(decoded_sha256=hashlib.sha256(data).hexdigest(),
                          capture_sha256=hashlib.sha256(samples).hexdigest(),
                          start_snapshot_sha256=hashlib.sha256(first.read_bytes()).hexdigest(),
                          end_snapshot_sha256=hashlib.sha256(last.read_bytes()).hexdigest())
            command = [sys.executable, str(Path(__file__).with_name("reconcile.py")),
                       "referee", str(raw), str(first), str(last), "--source", "line-capture",
                       "--throughput", "referee-115200", "--line-timing", str(timing),
                       "--line-samples", str(original)]
            timing.write_text(json.dumps(record), encoding="utf-8")
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 3, result.stderr + result.stdout)
            report = json.loads(result.stdout)
            self.assertEqual(report["byte_result"], "PASS")
            self.assertEqual(report["throughput"]["calculation_result"], "PASS")
            self.assertAlmostEqual(report["throughput"]["activity_seconds"], 60, places=2)
            self.assertEqual(report["result"], "HARDWARE_VERIFICATION_PENDING")
            self.assertEqual(report["evidence_binding"]["status"], "PENDING_INDEPENDENT_REVIEW")
            self.assertIn("do not prove one physical run", report["evidence_binding"]["review_required"])
            self.assertEqual(report["evidence_binding"]["artifacts"], {
                "line_samples": record["capture_sha256"],
                "raw": record["decoded_sha256"],
                "start": record["start_snapshot_sha256"],
                "end": record["end_snapshot_sha256"],
            })
            original_index = command.index("--line-samples") + 1
            command[original_index] = str(first)
            timing.write_text(json.dumps({**record, "capture_sha256": record["start_snapshot_sha256"]}),
                              encoding="utf-8")
            reused = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(reused.returncode, 2, reused.stderr or reused.stdout)
            self.assertIn("original analyzer capture must be separate", json.loads(reused.stdout)["error"])
            command[original_index] = str(original)
            for changes, pattern in (({"decoded_sha256": "wrong"}, "decoded_sha256"),
                                     ({"capture_sha256": "wrong"}, "capture_sha256"),
                                     ({"start_snapshot_sha256": "wrong"}, "start_snapshot_sha256"),
                                     ({"end_snapshot_sha256": "wrong"}, "end_snapshot_sha256"),
                                     ({"window": "other"}, "same capture window"),
                                     ({"trial_id": "other-trial"}, "same trial"),
                                     ({"sample_rate_hz": 0}, "timing interval"),
                                     ({"baud_end_sample": 50}, "timing interval"),
                                     ({"baud_bits": True}, "baud_bits")):
                with self.subTest(changes=changes):
                    timing.write_text(json.dumps({**record, **changes}), encoding="utf-8")
                    invalid = subprocess.run(command, capture_output=True, text=True)
                    self.assertEqual(invalid.returncode, 2, invalid.stderr)
                    self.assertIn(pattern, json.loads(invalid.stdout)["error"])

            for trial_id, pattern in (("different-trial", "same trial"), (None, "trial_id"), ("", "trial_id")):
                with self.subTest(snapshot_trial_id=trial_id):
                    wrong_end = {**end, "trial_id": trial_id}
                    if trial_id is None:
                        del wrong_end["trial_id"]
                    last.write_text(json.dumps(wrong_end), encoding="utf-8")
                    updated = {**record, "end_snapshot_sha256": hashlib.sha256(last.read_bytes()).hexdigest()}
                    timing.write_text(json.dumps(updated), encoding="utf-8")
                    invalid = subprocess.run(command, capture_output=True, text=True)
                    self.assertEqual(invalid.returncode, 2, invalid.stderr)
                    self.assertIn(pattern, json.loads(invalid.stdout)["error"])

            timing.write_text(json.dumps(record), encoding="utf-8")
            end["capture"]["sampled_ms"] += 1
            last.write_text(json.dumps(end), encoding="utf-8")
            invalid = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(invalid.returncode, 2)
            self.assertIn("end_snapshot_sha256", json.loads(invalid.stdout)["error"])

            for path in (raw, original):
                with self.subTest(missing=path.name):
                    missing = str(path.with_suffix(".missing"))
                    incomplete = [missing if arg == str(path) else arg for arg in command]
                    invalid = subprocess.run(incomplete, capture_output=True, text=True)
                    self.assertEqual(invalid.returncode, 2, invalid.stderr)
                    report = json.loads(invalid.stdout)
                    self.assertEqual(report["result"], "INVALID")
                    self.assertIn(Path(missing).name, report["error"])
                    self.assertNotIn("evidence_binding", report)

            short_timing = line_timing(115200, len(data))
            short_timing["last_stop_end_sample"] = 100 + len(data) * 300
            short_end = json.loads(last.read_text(encoding="utf-8"))
            short_end["capture"]["sampled_ms"] = 90130
            last.write_text(json.dumps(short_end), encoding="utf-8")
            short_timing.update(decoded_sha256=record["decoded_sha256"],
                                capture_sha256=record["capture_sha256"],
                                start_snapshot_sha256=record["start_snapshot_sha256"],
                                end_snapshot_sha256=hashlib.sha256(last.read_bytes()).hexdigest(),
                                trial_id=record["trial_id"])
            timing.write_text(json.dumps(short_timing), encoding="utf-8")
            invalid = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(invalid.returncode, 1)
            self.assertEqual(json.loads(invalid.stdout)["result"], "FAIL")
            self.assertEqual(json.loads(invalid.stdout)["throughput"]["calculation_result"], "FAIL")

            command[command.index("line-capture")] = "synthetic-replay"
            invalid = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(invalid.returncode, 2)
            self.assertIn("requires referee line-capture", invalid.stderr)
