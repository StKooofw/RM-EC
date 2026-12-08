"""Prepare complete Board C candidate and restoration sectors offline."""

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "debug"))
from firmware_evidence import FLASH, SECTORS, compare, digest, read_hex


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("trusted", type=Path, nargs=2, metavar="ARCHIVE")
    parser.add_argument("capture_a", type=Path, nargs=2, metavar="READ_A")
    parser.add_argument("capture_b", type=Path, nargs=2, metavar="READ_B")
    parser.add_argument("--sector2", type=Path, nargs=3, metavar=("ARCHIVE", "READ_A", "READ_B"),
                        help="three complete Sector 2 files for a candidate that reaches Sector 2")
    parser.add_argument("--output", type=Path, required=True, help="new directory under ignored out/")
    args = parser.parse_args(argv)
    if not args.output.resolve().is_relative_to(ROOT / "out"):
        parser.error("output must be under this worktree's ignored out/")

    inputs = list(zip(args.trusted, args.capture_a, args.capture_b))
    if args.sector2:
        inputs.append(args.sector2)
    sizes = SECTORS["board_c"][:len(inputs)]
    sector_range = "0/1/2" if args.sector2 else "0/1"
    candidate = args.candidate.read_bytes()
    ranges = read_hex(candidate.decode("ascii"))
    if args.sector2 and not any(address + len(payload) > FLASH + sum(sizes[:2])
                                for address, payload in ranges):
        parser.error("--sector2 requires candidate HEX payload in Sector 2")
    expected = bytearray(b"\xff" * sum(sizes))
    for address, payload in ranges:
        offset = address - FLASH
        if offset + len(payload) > len(expected):
            parser.error(f"candidate HEX must fit in Board C Sector {sector_range}")
        expected[offset:offset + len(payload)] = payload

    files = []
    sectors = []
    offset = 0
    for sector, (size, captures) in enumerate(zip(sizes, inputs)):
        sources = compare("board_c", captures, sector)
        if any(source["differences"] for source in sources):
            print(json.dumps(sources, indent=2), file=sys.stderr)
            parser.error(f"Sector {sector} backup mismatch")
        restore = captures[0].read_bytes()
        if len(restore) != size or digest(restore) != sources[0]["sha256"]:
            parser.error(f"Sector {sector} archive changed during comparison")
        candidate_sector = bytes(expected[offset:offset + size])
        files.extend([(f"candidate-s{sector}.bin", candidate_sector), (f"restore-s{sector}.bin", restore)])
        sectors.append({
            "sector": sector,
            "start": f"0x{FLASH + offset:08x}",
            "length": size,
            "candidate_sha256": digest(candidate_sector),
            "restore_sha256": digest(restore),
            "sources": sources,
        })
        offset += size

    args.output.mkdir()
    for name, data in files:
        (args.output / name).write_bytes(data)
    (args.output / "images.json").write_text(json.dumps({
        "hex_sha256": digest(candidate),
        "candidate_gap_byte_after_sector_erase": "0xff",
        "sectors": sectors,
    }, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
