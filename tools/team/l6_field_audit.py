"""Check sampled application state, output permission and freshness in a field log."""

import argparse
import json
from pathlib import Path
import re


TARGETS = {
    'f407': (0x2BA01477, 0x100F6413),
    'dmmc02': (0x6BA02477, 0x10016483),
}
PROFILES = [f'{board}-rtos-{mode}' for board in TARGETS for mode in ('debug', 'release')]
SAMPLE = re.compile(r'FIELD_SAMPLE (\d+) (STABLE|CHANGED) CFSR=([0-9a-f]{8}) '
                    r'HFSR=([0-9a-f]{8}) FIRST=\{([^{}]+)\} SECOND=\{([^{}]+)\}', re.I)
MASK = 0xFFFFFFFF
COUNTERS = ((2, 'sample'), (3, 'timeout'), (4, 'recovery'), (6, 'safety action'))


def words(text):
    fields = text.split()
    if len(fields) != 10 or any(not re.fullmatch(r'0x[0-9a-f]{1,8}|[0-9]{1,10}', word, re.I)
                                for word in fields):
        raise ValueError('expected ten 32-bit observation words')
    values = tuple(int(word, 16 if word.lower().startswith('0x') else 10) for word in fields)
    if any(value > MASK for value in values):
        raise ValueError('observation word exceeds 32 bits')
    return values


def captures(text, profile):
    dp, mcu = TARGETS[profile.split('-', 1)[0]]
    expected = f'FIELD_ID {profile} {dp:08x} {mcu:08x}'
    identity = False
    rows = []
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith('FIELD_ID'):
            if identity or line.lower() != expected.lower():
                raise ValueError('unexpected or duplicate target identity')
            identity = True
        if not line.startswith('FIELD_SAMPLE'):
            continue
        match = SAMPLE.fullmatch(line)
        if not identity or match is None or int(match[1]) != len(rows) + 1:
            raise ValueError('missing identity or malformed/out-of-order sample')
        first, second = words(match[5]), words(match[6])
        stable = first == second
        if stable != (match[2].upper() == 'STABLE'):
            raise ValueError('duplicate-read marker does not match raw words')
        if int(match[3], 16) or int(match[4], 16):
            raise ValueError(f'core fault at sample {match[1]}')
        if first[7] or second[7]:
            raise ValueError(f'application error at sample {match[1]}')
        rows.append(first if stable else None)
    if len(rows) != 64:
        raise ValueError(f'expected 64 samples, found {len(rows)}')
    return rows


def progress(before, after):
    return 0 < ((after - before) & MASK) < (1 << 31)


def reconcile(rows):
    running = stopped = None
    previous = None
    cycles = 0
    for index, row in enumerate(rows, start=1):
        if row is None:
            continue
        if previous is not None:
            for field, name in COUNTERS:
                if ((row[field] - previous[field]) & MASK) >= (1 << 31):
                    raise ValueError(f'{name} counter regressed at sample {index}')
        previous = row
        link, stamp, samples, timeouts, recoveries, state_reason, actions, _, flags, applied = row
        state, reason = state_reason & 0xff, (state_reason >> 8) & 0xff
        if state == 2:
            # READY is permitted between recovery and an explicit start.
            if flags & 0xffff != 0x0101 or applied != 0:
                raise ValueError(f'unsafe READY sample {index}')
            continue
        if state == 1 and running is None:
            if flags & 0xffff != 0x0101 or applied != 0:
                raise ValueError(f'unsafe INITIALIZING sample {index}')
            continue
        if state == 4:
            if link & 0xff != 2 or reason != 3 or flags & 0xffff != 0x0101 or applied != 0:
                raise ValueError(f'unsafe SAFE_STOP sample {index}')
            if running is not None and stamp == running[1] and samples == running[2]:
                # With no new sample the daemon can go offline only once.
                if ((timeouts - running[3]) & MASK != 1 or recoveries != running[4] or
                        (actions - running[6]) & MASK != 1):
                    raise ValueError(f'inconsistent stop transition counts at sample {index}')
                stopped = row
            else:
                stopped = None
            continue
        if (state != 3 or reason != 0 or link & 0xff != 1 or flags & 0xffff != 0 or
                applied != stamp):
            raise ValueError(f'invalid RUNNING or unexpected state at sample {index}')
        if stopped is not None:
            if timeouts == stopped[3]:
                if (recoveries - stopped[4]) & MASK != 1:
                    raise ValueError(f'inconsistent recovery transition counts at sample {index}')
                if not progress(stopped[1], stamp) or not progress(stopped[2], samples):
                    raise ValueError(f'fresh input or recovery not observed at sample {index}')
                # The starter reasserts inhibit on recovery, then explicitly enables on start.
                if ((actions - stopped[6]) & MASK) != 2:
                    raise ValueError(f'expected two recovery/start safety actions at sample {index}')
                cycles += 1
            stopped = None
        running = row
    return {
        'samples': len(rows),
        'stable_samples': sum(row is not None for row in rows),
        'observed_recoveries': cycles,
        'checks_pass': cycles >= 3,
    }


def main():
    parser = argparse.ArgumentParser(
        description=__doc__,
        epilog='Save OpenOCD exit status, capture duration, image identity and restore evidence separately.',
    )
    parser.add_argument('profile', choices=PROFILES)
    parser.add_argument('log', type=Path)
    args = parser.parse_args()
    try:
        report = reconcile(captures(args.log.read_text(encoding='utf-8-sig'), args.profile))
    except (OSError, ValueError) as exc:
        parser.exit(1, f'{exc}\n')
    print(json.dumps(report, indent=2))
    return 0 if report['checks_pass'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
