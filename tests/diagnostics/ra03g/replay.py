"""Generate offline synthetic UART data and expected RX counts. No serial I/O."""

import argparse
import hashlib
import json
from pathlib import Path

DBUS = bytes.fromhex("00 a4 34 00 01 58 00 00 00 00 00 00 00 00 00 00 00 00")


def crc(data, value, polynomial):
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (polynomial if value & 1 else 0)
    return value


def referee(sequence):
    # 0x0201, 13-byte robot state payload, 80 W limit, output flag clear.
    header = bytes((0xA5, 13, 0, sequence & 0xFF))
    payload = bytearray(13)
    payload[0] = 1
    payload[10] = 80
    body = header + bytes((crc(header, 0xFF, 0x8C), 1, 2)) + payload
    return body + crc(body, 0xFFFF, 0x8408).to_bytes(2, "little")


def byte_hash(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return f"0x{value:08x}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("protocol", choices=("dbus", "referee"))
    parser.add_argument("frames", type=int)
    parser.add_argument("output", type=Path, help="new raw output file under ignored out/")
    args = parser.parse_args()
    if args.frames < 1:
        parser.error("frames must be positive")
    ignored = Path(__file__).resolve().parents[3] / "out"
    if not args.output.resolve().is_relative_to(ignored):
        parser.error("the raw output must be under this worktree's ignored out/")

    if args.protocol == "dbus":
        data = DBUS * args.frames
    else:
        cycle = b"".join(referee(sequence) for sequence in range(256))
        repetitions, remainder = divmod(args.frames, 256)
        data = cycle * repetitions + cycle[:remainder * len(referee(0))]
    with args.output.open("xb") as output:
        output.write(data)
    print(json.dumps({
        "source": "synthetic replay file",
        "protocol": args.protocol,
        "frames": args.frames,
        "bytes": len(data),
        "fnv1a32": byte_hash(data),
        "sha256": hashlib.sha256(data).hexdigest(),
    }, indent=2))


if __name__ == "__main__":
    main()
