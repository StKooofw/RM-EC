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
