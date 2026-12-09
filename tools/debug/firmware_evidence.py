"""Inspect STM32 application HEX files and compare complete Flash readbacks."""

import argparse
import hashlib
import json
import re
from pathlib import Path

FLASH = 0x08000000
FLASH_END = FLASH + 1024 * 1024
SECTORS = {
    "board_c": [0x4000] * 4 + [0x10000] + [0x20000] * 7,
    "dmmc02": [0x20000] * 8,
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read_hex(text):
    ranges = []
    upper = 0
    eof = False
    for line in text.splitlines():
        if eof or not re.fullmatch(r":[0-9a-fA-F]{10,520}", line):
            raise ValueError("invalid record or trailing input")
        raw = bytes.fromhex(line[1:])
        size, offset, kind = raw[0], int.from_bytes(raw[1:3], "big"), raw[3]
        if len(raw) != size + 5 or sum(raw) & 0xff:
            raise ValueError("invalid HEX length or checksum")
        data = raw[4:-1]
        if kind == 0 and size and offset + size <= 0x10000:
            address = upper + offset
            if not FLASH <= address < address + size <= FLASH_END:
                raise ValueError(f"record outside application Flash at {address:#010x}")
            ranges.append((address, data))
        elif kind == 1 and offset == 0 and size == 0:
            eof = True
        elif kind == 4 and offset == 0 and size == 2:
            upper = int.from_bytes(data, "big") << 16
        elif kind == 5 and offset == 0 and size == 4:
            continue
        else:
            raise ValueError(f"unsupported HEX record type {kind:#04x} or shape")
    if not eof or not ranges:
        raise ValueError("HEX needs an end record and application payload")
    ranges.sort()
    merged = []
    for address, data in ranges:
        if merged:
            start, previous = merged[-1]
            if address < start + len(previous):
                raise ValueError(f"overlapping HEX data at {address:#010x}")
            if address == start + len(previous):
                previous.extend(data)
                continue
        merged.append((address, bytearray(data)))
    if merged[0][0] != FLASH or len(merged[0][1]) < 8:
        raise ValueError("application HEX lacks the initial vector-table words")
    return merged


def payload_sha256(ranges):
    """Bind the Flash bytes to their addresses and lengths, excluding HEX holes."""
    fingerprint = hashlib.sha256()
    for address, data in ranges:
        fingerprint.update(address.to_bytes(4, "big"))
        fingerprint.update(len(data).to_bytes(4, "big"))
        fingerprint.update(data)
    return fingerprint.hexdigest()


def inspect(board, image):
    data = image.read_bytes()
    ranges = read_hex(data.decode("ascii"))
    sectors = []
    start = FLASH
    for index, size in enumerate(SECTORS[board]):
        end = start + size
        if any(address < end and address + len(payload) > start for address, payload in ranges):
            sectors.append(dict(index=index, start=f"{start:#010x}", size=size))
        start = end
    return dict(board=board, hex=str(image), sha256=digest(data),
                payload_bytes=sum(len(payload) for _, payload in ranges), sectors=sectors,
                ranges=[dict(start=f"{address:#010x}", length=len(payload))
                        for address, payload in ranges])


def compare(board, captures, sector=0):
    if not 0 <= sector < len(SECTORS[board]):
        raise ValueError(f"invalid Flash sector {sector} for {board}")
    start = FLASH + sum(SECTORS[board][:sector])
    file_ids = set()
    for path in captures:
        info = path.stat()
        file_ids.add((info.st_dev, info.st_ino))
    if len(file_ids) != len(captures):
        raise ValueError("each readback and the trusted image need separate files")
    images = [path.read_bytes() for path in captures]
    if any(len(image) != SECTORS[board][sector] for image in images):
        raise ValueError(f"all files must be full Sector {sector} images for this board")
    expected = images[0]
    return [
        dict(file=str(path), size=len(image), sha256=digest(image),
             differences=[dict(address=f"{start + i:#010x}", expected=left, actual=right, xor=left ^ right)
                          for i, (left, right) in enumerate(zip(expected, image)) if left != right])
        for path, image in zip(captures, images)
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    for command in ("inspect", "compare-sector"):
        sub = commands.add_parser(command)
        sub.add_argument("board", choices=SECTORS)
        sub.add_argument("image", type=Path)
        if command == "compare-sector":
            sub.add_argument("readbacks", nargs="+", type=Path)
            sub.add_argument("--sector", type=int, default=0)
    args = parser.parse_args()
    try:
        if args.command == "inspect":
            report = inspect(args.board, args.image)
            result = 0
        else:
            files = compare(args.board, [args.image, *args.readbacks], args.sector)
            result = int(any(entry["differences"] for entry in files))
            report = dict(board=args.board, sector=args.sector, matched=result == 0,
                          trusted=str(args.image), files=files)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))
    return result


if __name__ == "__main__":
    raise SystemExit(main())
