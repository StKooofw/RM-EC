import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "debug"))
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
