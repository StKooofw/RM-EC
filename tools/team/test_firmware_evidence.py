import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "debug"))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/diagnostics/ra03g"))
import board_c_images
import firmware_images
from firmware_evidence import compare, inspect, read_hex


def record(kind, offset, data=b""):
    raw = bytes([len(data)]) + offset.to_bytes(2, "big") + bytes([kind]) + data
    return ":" + (raw + bytes([-sum(raw) & 0xff])).hex()


class FirmwareEvidenceTests(unittest.TestCase):
    def test_sparse_payload_crosses_sector_boundary(self):
        text = "\n".join([record(4, 0, b"\x08\x00"), record(0, 0, bytes(8)),
                          record(0, 0x3fff, b"\x9a\x3b"), record(1, 0)])
        with tempfile.TemporaryDirectory() as directory:
            image = Path(directory) / "robot.hex"
            image.write_text(text, encoding="ascii")
            info = inspect("board_c", image)
            self.assertEqual(info["payload_bytes"], 10)
            self.assertEqual([sector["index"] for sector in info["sectors"]], [0, 1])
            self.assertEqual([sector["index"] for sector in inspect("dmmc02", image)["sectors"]], [0])

    def test_rejects_checksum_overlap_and_non_application_data(self):
        upper, data, eof = record(4, 0, b"\x08\x00"), record(0, 0, bytes(8)), record(1, 0)
        for records in ([upper, data[:-2] + "00", eof], [upper, data, data, eof],
                        [record(4, 0, b"\x1f\xff"), data, eof], [upper, data]):
            with self.assertRaises(ValueError):
                read_hex("\n".join(records))

    def test_sector_diff_reports_address_and_bits(self):
        with tempfile.TemporaryDirectory() as directory:
            expected = Path(directory) / "expected.bin"
            capture = Path(directory) / "capture.bin"
            expected.write_bytes(bytes(0x4000))
            capture.write_bytes(bytes(0x3fff) + b"\x80")
            self.assertEqual(compare("board_c", [expected, capture])[1]["differences"],
                             [dict(address="0x08003fff", expected=0, actual=128, xor=128)])
            self.assertEqual(compare("board_c", [expected, capture], 1)[1]["differences"][0]["address"],
                             "0x08007fff")
            capture.write_bytes(bytes(0x3fff))
            with self.assertRaises(ValueError):
                compare("board_c", [expected, capture])

    def test_dmmc02_preflight_creates_candidate_and_restore_for_sector_zero(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            output = root / "out" / "prepared"
            candidate = root / "candidate.hex"
            candidate.write_text("\n".join([
                record(4, 0, b"\x08\x00"),
                record(0, 0, bytes(8)),
                record(0, 0x100, b"\x12\x34"),
                record(1, 0),
            ]), encoding="ascii")
            trusted = root / "trusted-s0.bin"
            read_a = root / "read-a-s0.bin"
            read_b = root / "read-b-s0.bin"
            sector = bytes([0x5A]) * 0x20000
            for path in (trusted, read_a, read_b):
                path.write_bytes(sector)

            with patch.object(firmware_images, "ROOT", root):
                firmware_images.main([
                    "dmmc02", str(candidate),
                    "--trusted", str(trusted),
                    "--read-a", str(read_a),
                    "--read-b", str(read_b),
                    "--output", str(output),
                ])

            manifest = json.loads((output / "images.json").read_text(encoding="utf-8"))
            expected = bytearray(b"\xff" * 0x20000)
            expected[:8] = bytes(8)
            expected[0x100:0x102] = b"\x12\x34"
            self.assertEqual(manifest["board"], "dmmc02")
            self.assertEqual([row["sector"] for row in manifest["sectors"]], [0])
            self.assertEqual((output / "candidate-s0.bin").read_bytes(), bytes(expected))
            self.assertEqual((output / "restore-s0.bin").read_bytes(), sector)

    def test_generic_preflight_rejects_mismatched_readback_without_output(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            output = root / "out" / "rejected"
            candidate = root / "candidate.hex"
            candidate.write_text("\n".join([
                record(4, 0, b"\x08\x00"),
                record(0, 0, bytes(8)),
                record(1, 0),
            ]), encoding="ascii")
            trusted = root / "trusted-s0.bin"
            read_a = root / "read-a-s0.bin"
            read_b = root / "read-b-s0.bin"
            trusted.write_bytes(bytes(0x20000))
            read_a.write_bytes(bytes(0x20000))
            read_b.write_bytes(bytes([1]) + bytes(0x1FFFF))

            with patch.object(firmware_images, "ROOT", root):
                with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as caught:
                    firmware_images.main([
                        "dmmc02", str(candidate),
                        "--trusted", str(trusted),
                        "--read-a", str(read_a),
                        "--read-b", str(read_b),
                        "--output", str(output),
                    ])
            self.assertEqual(caught.exception.code, 2)
            self.assertFalse(output.exists())

    def test_generic_preflight_rejects_unbacked_candidate_sector(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            output = root / "out" / "rejected"
            candidate = root / "candidate.hex"
            candidate.write_text("\n".join([
                record(4, 0, b"\x08\x00"),
                record(0, 0, bytes(8)),
                record(4, 0, b"\x08\x02"),
                record(0, 0, b"\x42"),
                record(1, 0),
            ]), encoding="ascii")
            trusted = root / "trusted-s0.bin"
            read_a = root / "read-a-s0.bin"
            read_b = root / "read-b-s0.bin"
            for path in (trusted, read_a, read_b):
                path.write_bytes(bytes(0x20000))

            with patch.object(firmware_images, "ROOT", root):
                with self.assertRaisesRegex(ValueError, "exceeds the 1 supplied sectors"):
                    firmware_images.prepare("dmmc02", candidate, [trusted], [read_a], [read_b], output)
            self.assertFalse(output.exists())

    def test_board_c_preflight_prepares_each_supplied_sector(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            output = root / "out" / "prepared"
            candidate = root / "candidate.hex"
            candidate.write_text("\n".join([
                record(4, 0, b"\x08\x00"),
                record(0, 0, bytes(8)),
                record(0, 0x4000, b"\x9a"),
                record(1, 0),
            ]), encoding="ascii")
            trusted, read_a, read_b = [], [], []
            for session in ("trusted", "read-a", "read-b"):
                captures = []
                for sector in range(2):
                    capture = root / f"{session}-s{sector}.bin"
                    capture.write_bytes(bytes([sector + 1]) * 0x4000)
                    captures.append(capture)
                if session == "trusted":
                    trusted = captures
                elif session == "read-a":
                    read_a = captures
                else:
                    read_b = captures

            with patch.object(firmware_images, "ROOT", root):
                firmware_images.prepare("board_c", candidate, trusted, read_a, read_b, output)

            manifest = json.loads((output / "images.json").read_text(encoding="utf-8"))
            self.assertEqual([row["sector"] for row in manifest["sectors"]], [0, 1])
            sector0 = bytearray(b"\xff" * 0x4000)
            sector0[:8] = bytes(8)
            self.assertEqual((output / "candidate-s0.bin").read_bytes(), bytes(sector0))
            self.assertEqual((output / "candidate-s1.bin").read_bytes(),
                             b"\x9a" + b"\xff" * 0x3fff)
            self.assertEqual((output / "restore-s1.bin").read_bytes(), bytes([2]) * 0x4000)

    def test_board_c_preflight_requires_separate_verified_sector2_reads(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            output = root / "out"
            output.mkdir()
            image = root / "robot.hex"
            header = [record(4, 0, b"\x08\x00"), record(0, 0, bytes(8))]
            image.write_text("\n".join(header + [record(0, 0x7fff, b"\x9a\x3b"), record(1, 0)]), encoding="ascii")
            historical = []
            for session in ("archive", "read-a", "read-b"):
                captures = []
                for sector in range(3):
                    capture = root / f"{session}-s{sector}.bin"
                    capture.write_bytes(bytes([sector]) * 0x4000)
                    captures.append(str(capture))
                historical.append(captures)
            args = [str(image), *(path for captures in historical for path in captures[:2])]
            sector2 = ["--sector2", *(paths[2] for paths in historical)]

            def reject(options, destination, error):
                with contextlib.redirect_stderr(io.StringIO()) as stderr, self.assertRaises(SystemExit) as caught:
                    board_c_images.main([*args, *options, "--output", str(destination)])
                self.assertEqual(caught.exception.code, 2)
                self.assertIn(error, stderr.getvalue())
                self.assertFalse(destination.exists())

            with patch.object(board_c_images, "ROOT", root):
                reject([], output / "missing", "Sector 0/1")
                with self.assertRaisesRegex(ValueError, "separate files"):
                    board_c_images.main([*args, "--sector2", historical[0][2], historical[1][2],
                                         historical[1][2], "--output", str(output / "duplicate")])
                self.assertFalse((output / "duplicate").exists())
                alias = root / "read-a-s2-hardlink.bin"
                os.link(historical[1][2], alias)
                with self.assertRaisesRegex(ValueError, "separate files"):
                    board_c_images.main([*args, "--sector2", historical[0][2], historical[1][2],
                                         str(alias), "--output", str(output / "hardlink")])
                self.assertFalse((output / "hardlink").exists())
                changed = Path(historical[2][2])
                changed.write_bytes(bytes(0x4000))
                reject(sector2, output / "mismatch", "Sector 2 backup mismatch")
                changed.write_bytes(bytes([2]) * 0x4000)
                ready = output / "ready"
                board_c_images.main([*args, *sector2, "--output", str(ready)])
                manifest = json.loads((ready / "images.json").read_text(encoding="utf-8"))
                self.assertEqual([row["sector"] for row in manifest["sectors"]], [0, 1, 2])
                self.assertEqual((ready / "candidate-s1.bin").read_bytes()[-1], 0x9a)
                self.assertEqual((ready / "candidate-s2.bin").read_bytes(), b"\x3b" + b"\xff" * 0x3fff)
                self.assertEqual((ready / "restore-s2.bin").read_bytes(), bytes([2]) * 0x4000)

                image.write_text("\n".join(header + [record(1, 0)]), encoding="ascii")
                reject(sector2, output / "unused", "requires candidate HEX payload in Sector 2")
                legacy = output / "legacy"
                board_c_images.main([*args, "--output", str(legacy)])
                manifest = json.loads((legacy / "images.json").read_text(encoding="utf-8"))
                self.assertEqual([row["sector"] for row in manifest["sectors"]], [0, 1])
