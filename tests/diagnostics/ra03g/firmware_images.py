"""Prepare complete STM32 candidate and restoration sectors offline."""

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "debug"))
from firmware_evidence import FLASH, SECTORS, compare, digest, read_hex


def prepare(board, candidate_path, trusted, read_a, read_b, output):
    sector_sizes = SECTORS[board]
    count = len(trusted)
    if count == 0 or len(read_a) != count or len(read_b) != count:
        raise ValueError("trusted, read-a, and read-b need the same nonzero sector count")
    if count > len(sector_sizes):
        raise ValueError(f"too many sectors for {board}")

    candidate = candidate_path.read_bytes()
    ranges = read_hex(candidate.decode("ascii"))
    covered_length = sum(sector_sizes[:count])
    if any(address + len(payload) > FLASH + covered_length for address, payload in ranges):
        raise ValueError(f"candidate HEX exceeds the {count} supplied sectors for {board}")

    expected = bytearray(b"\xff" * covered_length)
    for address, payload in ranges:
        offset = address - FLASH
        expected[offset:offset + len(payload)] = payload

    sectors = []
    files = []
    offset = 0
    for sector, size in enumerate(sector_sizes[:count]):
        sources = compare(board, [trusted[sector], read_a[sector], read_b[sector]], sector)
        if any(source["differences"] for source in sources):
            raise ValueError(f"Sector {sector} archive and independent readbacks differ: "
                             f"{json.dumps(sources)}")

        restore = trusted[sector].read_bytes()
        if len(restore) != size or digest(restore) != sources[0]["sha256"]:
            raise ValueError(f"Sector {sector} trusted archive changed during comparison")
        candidate_sector = bytes(expected[offset:offset + size])
        files.extend([
            (f"candidate-s{sector}.bin", candidate_sector),
            (f"restore-s{sector}.bin", restore),
        ])
        sectors.append({
            "sector": sector,
            "start": f"0x{FLASH + offset:08x}",
            "length": size,
            "candidate_sha256": digest(candidate_sector),
            "restore_sha256": digest(restore),
            "sources": sources,
        })
        offset += size

    output.mkdir(parents=True)
    for name, data in files:
        (output / name).write_bytes(data)
    (output / "images.json").write_text(json.dumps({
        "board": board,
        "hex_sha256": digest(candidate),
        "candidate_gap_byte_after_sector_erase": "0xff",
        "sectors": sectors,
    }, indent=2) + "\n", encoding="utf-8")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("board", choices=SECTORS)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--trusted", type=Path, nargs="+", required=True,
                        help="one trusted full-sector archive per candidate sector")
    parser.add_argument("--read-a", type=Path, nargs="+", required=True,
                        help="first independent full-sector readback per sector")
    parser.add_argument("--read-b", type=Path, nargs="+", required=True,
                        help="second independent full-sector readback per sector")
    parser.add_argument("--output", type=Path, required=True,
                        help="new directory under ignored out/")
    args = parser.parse_args(argv)
    if not args.output.resolve().is_relative_to(ROOT / "out"):
        parser.error("output must be under this worktree's ignored out/")
    if args.output.exists():
        parser.error("output directory already exists")

    try:
        prepare(args.board, args.candidate, args.trusted, args.read_a, args.read_b, args.output)
    except (OSError, UnicodeError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
