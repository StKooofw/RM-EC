"""Reconcile halted Robot/BMI088 observations with a versioned firmware manifest."""
import argparse
import csv
import hashlib
import json
import math
import re
import sys
from pathlib import Path

# Support tools/team alongside tools/debug or the flat field ZIP layout.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'debug'))
from firmware_evidence import payload_sha256, read_hex

UINT32_MAX = (1 << 32) - 1
TILT_AGE_MS = 100
TARGET_ID = {"board_c": 0x100F6413, "dmmc02": 0x10016483}
FIELDS = (
    'id', 'tick', 'runs', 'overruns', 'execution_ms', 'jitter_ms', 'stack_free_words',
    'budget_ms', 'stack_words', 'samples', 'tilt_valid', 'tilt_sequence', 'tilt_ms',
)


def sha256(path):
    with path.open('rb') as stream:
        digest = hashlib.sha256()
        for block in iter(lambda: stream.read(65536), b''):
            digest.update(block)
    return digest.hexdigest()


def verify_images(manifest, board, elf, image):
    with manifest.open(encoding='utf-8-sig', newline='') as stream:
        rows = list(csv.DictReader(stream))
    elf_digest = sha256(elf)
    elf_rows = [r for r in rows if r['board'] == board and r['sha256'].lower() == elf_digest
                and Path(r['artifact'].replace('\\', '/')).suffix == '.elf']
    if len(elf_rows) != 1:
        raise ValueError(f'expected one versioned manifest entry for the {board} elf')
    row, = elf_rows
    source = row.get('source') or row.get('commit')
    if not source or not re.fullmatch(r'[0-9a-f]{40}', source):
        raise ValueError('manifest source must be a full commit SHA')
    preset = row['preset']
    if not preset or not preset.strip():
        raise ValueError('manifest preset must be named')

    image_digest = sha256(image)
    # Standard and debugger Release builds can share their HEX bytes.
    hex_rows = [r for r in rows if r['board'] == board and r['preset'] == preset
                and (r.get('source') or r.get('commit')) == source
                and r['sha256'].lower() == image_digest
                and Path(r['artifact'].replace('\\', '/')).suffix == '.hex']
    if len(hex_rows) != 1:
        raise ValueError(f'expected one versioned manifest entry for the {board} hex at {source}/{preset}')
    return {'board': board, 'source': source, 'preset': preset,
            'payload_sha256': payload_sha256(read_hex(image.read_text(encoding='ascii'))),
            'elf': {'path': str(elf), 'sha256': elf_digest},
            'hex': {'path': str(image), 'sha256': image_digest}}


def parse_snapshots(log_text, image):
    samples = []
    identity = None
    for line in log_text.splitlines():
        fields = line.split()
        if not fields or fields[0] != 'RMEC_IMU_V3':
            continue
        if len(fields) != len(FIELDS) + 9:
            raise ValueError('malformed RMEC_IMU_V3 row')
        session, elf_hash, payload_hash, mcu_id, flash_kib = fields[1:6]
        if not re.fullmatch(r'[0-9a-f]{32}', session):
            raise ValueError('invalid GDB session identity')
        if identity is not None and identity != session:
            raise ValueError('snapshots came from different GDB sessions')
        identity = session
        if elf_hash != image['elf']['sha256']:
            raise ValueError('GDB loaded ELF does not match the selected candidate')
        if payload_hash != image['payload_sha256']:
            raise ValueError('GDB target Flash payload does not match the selected HEX')
        if mcu_id != f"{TARGET_ID[image['board']]:08x}" or flash_kib != '1024':
            raise ValueError('GDB target MCU identity or Flash capacity does not match the selected board')
        numbers = fields[6:6 + len(FIELDS)]
        if any(not n.isascii() or not n.isdecimal() or int(n) > UINT32_MAX for n in numbers):
            raise ValueError('snapshot integers must be unsigned 32-bit values')
        row = dict(zip(FIELDS, map(int, numbers)))
        row['up'] = list(map(float, fields[-3:]))
        if (not row['id'] or row['tilt_valid'] not in (0, 1) or not row['runs'] or
                not row['budget_ms'] or not row['stack_words'] or
                not all(math.isfinite(value) for value in row['up']) or
                row['stack_free_words'] > row['stack_words'] or
                row['overruns'] > row['runs']):
            raise ValueError('snapshot contract or counters are inconsistent')
        samples.append(row)
    if len(samples) != 2 or [r['id'] for r in samples] != [1, 2]:
        raise ValueError('capture exactly two connection-bound V3 snapshots (ID 1 and ID 2)')
    return samples, {'session': identity, 'mcu_id': mcu_id, 'flash_kib': int(flash_kib)}


def reconcile(before, after, min_window_ms):
    if any(before[k] != after[k] for k in ('budget_ms', 'stack_words')):
        raise ValueError('task contract changed during the capture')
    if any(after[k] < before[k] for k in ('runs', 'overruns', 'execution_ms', 'jitter_ms')):
        raise ValueError('task counters went backwards; check reset and image identity')
    window = (after['tick'] - before['tick']) & UINT32_MAX
    if not min_window_ms <= window <= UINT32_MAX // 2:
        raise ValueError('capture window is too short or its time order is ambiguous')
    if after['runs'] == UINT32_MAX or after['overruns'] == UINT32_MAX:
        raise ValueError('task counters are saturated')
    runs = after['runs'] - before['runs']
    overruns = after['overruns'] - before['overruns']
    age = (after['tick'] - after['tilt_ms']) & UINT32_MAX
    norm = math.hypot(*after['up']) if after['tilt_valid'] else None
    orientation = (after['tilt_valid'] and age < TILT_AGE_MS and norm is not None
                   and 0.99 <= norm <= 1.01)
    advances = (after['samples'] - before['samples']) & UINT32_MAX
    if advances > UINT32_MAX // 2:
        raise ValueError('sample counter went backwards; check for reset')
    tilt_offset = (after['tilt_ms'] - before['tick']) & UINT32_MAX
    tilt_advance = (after['tilt_sequence'] - before['samples']) & UINT32_MAX
    # The Robot can consume the latest publication before the sampler updates
    # its debugger-visible counter. At most one publication can be in flight.
    tilt_consumed_in_window = (after['tilt_valid'] and 0 < tilt_offset <= window
                               and 0 < tilt_advance <= advances + 1)
    checks = {
        'completed_robot_cycles': runs > 0,
        'new_bmi088_samples': advances > 0,
        'no_window_overruns': overruns == 0,
        'recorded_max_within_budget': after['execution_ms'] <= after['budget_ms'],
        'stack_has_headroom_at_snapshot': after['stack_free_words'] > 0,
        'fresh_unit_up_at_final_snapshot': bool(orientation),
        'tilt_consumed_in_window': bool(tilt_consumed_in_window),
    }
    return {'window_ms': window, 'robot_cycles': runs, 'new_samples': advances,
            'new_overruns': overruns, 'tilt_age_ms': age if after['tilt_valid'] else None,
            'checks': checks, 'checks_pass': all(checks.values())}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--manifest', required=True, type=Path)
    parser.add_argument('--board', choices=('board_c', 'dmmc02'), required=True)
    parser.add_argument('--elf', required=True, type=Path)
    parser.add_argument('--hex', required=True, type=Path)
    parser.add_argument('--min-window-ms', type=int, default=10000)
    args = parser.parse_args()
    if not 1 <= args.min_window_ms <= UINT32_MAX // 2:
        parser.error('--min-window-ms is out of range')
    try:
        image = verify_images(args.manifest, args.board, args.elf, args.hex)
        raw = args.log.read_bytes()
        (before, after), target = parse_snapshots(raw.decode('utf-8-sig'), image)
        report = reconcile(before, after, args.min_window_ms)
        report.update(image=image, target=target, raw_sha256=hashlib.sha256(raw).hexdigest(),
                      manifest_sha256=sha256(args.manifest), before=before, after=after,
                      scope='Two halted snapshots and cumulative counters. Flash comparison covers selected HEX payload bytes. Separate evidence is needed for physical accuracy, line activity and full-sector readback.')
        print(json.dumps(report, indent=2, allow_nan=False))
        return 0 if report['checks_pass'] else 1
    except (ValueError, OSError, KeyError) as error:
        parser.exit(2, f'Invalid or incomplete capture: {error}\n')


if __name__ == '__main__':
    raise SystemExit(main())
