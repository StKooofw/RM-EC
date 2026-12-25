import unittest

from l6_field_audit import captures, reconcile


PROFILE = 'dmmc02-rtos-release'
IDENTITY = f'FIELD_ID {PROFILE} 6ba02477 10016483'


def line(index, first, second=None, cfsr=0):
    second = first if second is None else second
    first_text = ' '.join(f'{value:#x}' for value in first)
    second_text = ' '.join(f'{value:#x}' for value in second)
    marker = 'STABLE' if first == second else 'CHANGED'
    return (f'FIELD_SAMPLE {index:02d} {marker} CFSR={cfsr:08x} HFSR=00000000 '
            f'FIRST={{{first_text}}} SECOND={{{second_text}}}')


def run(stamp, samples, timeouts, recoveries, actions):
    return 1, stamp, samples, timeouts, recoveries, 3, actions, 0, 0, stamp


def stop(stamp, samples, timeouts, recoveries, actions):
    return 2, stamp, samples, timeouts, recoveries, 0x0304, actions, 0, 0x0101, 0


def fixture():
    rows = [run(0xFFFFFF00, 1, 0, 0, 2)]
    for stamp in (0xF4, 0x2E8, 0x4DC):
        old = rows[-1]
        rows.append(stop(old[1], old[2], old[3] + 1, old[4], old[6] + 1))
        rows.append(run(stamp, old[2] + 1, old[3] + 1, old[4] + 1, old[6] + 3))
    return rows + [rows[-1]] * (64 - len(rows))


def log(rows):
    return '\n'.join([IDENTITY, *(line(i, row) for i, row in enumerate(rows, 1))])


class FieldAuditTest(unittest.TestCase):
    def test_three_recoveries_and_wrap(self):
        rows = fixture()
        text = log(rows).replace(line(64, rows[-1]), line(64, rows[-1], rows[0]))
        report = reconcile(captures(text, PROFILE))
        self.assertTrue(report['checks_pass'])
        self.assertEqual(report['observed_recoveries'], 3)
        self.assertEqual(report['stable_samples'], 63)

    def test_wrong_identity_and_incomplete_capture(self):
        text = log(fixture())
        for broken in (text.replace('10016483', '100f6413'), text.rsplit('\n', 1)[0],
                       text.replace('SAMPLE 64', 'SAMPLE 63'), text.replace('STABLE', 'CHANGED', 1)):
            with self.subTest(broken=broken[:70]), self.assertRaises(ValueError):
                captures(broken, PROFILE)

    def test_fault_in_changed_sample(self):
        rows = fixture()
        text = log(rows).replace(line(64, rows[-1]), line(64, rows[-1], rows[0], cfsr=1))
        with self.assertRaisesRegex(ValueError, 'core fault'):
            captures(text, PROFILE)

    def test_application_error_in_either_half_of_changed_sample(self):
        rows = fixture()
        last = rows[-1]
        failed = (*last[:7], 1, *last[8:])
        for first, second in ((failed, last), (last, failed)):
            with self.subTest(first=first), self.assertRaisesRegex(ValueError, 'application error'):
                captures(log(rows).replace(line(64, last), line(64, first, second)), PROFILE)

    def test_old_sample_cannot_be_reapplied(self):
        rows = fixture()
        rows[2] = run(rows[0][1], 2, 1, 1, 5)
        with self.assertRaisesRegex(ValueError, 'fresh input'):
            reconcile(captures(log(rows), PROFILE))

    def test_recovery_requires_inhibit_and_explicit_start_actions(self):
        for difference in (-1, 1):
            rows = [(*row[:6], row[6] + difference, *row[7:]) if index >= 2 else row
                    for index, row in enumerate(fixture())]
            with self.subTest(difference=difference), self.assertRaisesRegex(
                ValueError, 'expected two recovery/start safety actions at sample 3'
            ):
                reconcile(captures(log(rows), PROFILE))

    def test_one_stop_and_recovery_cannot_hide_extra_transitions(self):
        for first, field in ((1, 3), (1, 4), (1, 6), (2, 4)):
            rows = fixture()
            # Shift all subsequent counters too, so simple monotonicity still holds.
            for index in range(first, len(rows)):
                row = list(rows[index])
                row[field] += 1
                rows[index] = tuple(row)
            with self.subTest(first=first, field=field), self.assertRaisesRegex(
                ValueError, 'transition counts'
            ):
                reconcile(captures(log(rows), PROFILE))

    def test_ready_snapshot_can_split_recovery_and_start_actions(self):
        rows = fixture()
        started = rows[2]
        ready = (*started[:5], 2, started[6] - 1, 0, 0x0101, 0)
        rows = rows[:2] + [ready] + rows[2:-1]
        self.assertEqual(reconcile(captures(log(rows), PROFILE))['observed_recoveries'], 3)

    def test_stop_requires_output_zero_and_inhibit(self):
        rows = fixture()
        rows[1] = (*rows[1][:-1], 1)
        with self.assertRaisesRegex(ValueError, 'unsafe SAFE_STOP'):
            reconcile(captures(log(rows), PROFILE))

    def test_insufficient_observed_cycles(self):
        rows = fixture()
        rows[3] = None
        self.assertFalse(reconcile(rows)['checks_pass'])

    def test_later_running_sample_cannot_count_a_skipped_cycle(self):
        rows = fixture()
        rows[2] = None
        rows[3] = None
        self.assertEqual(reconcile(rows)['observed_recoveries'], 1)

    def test_recoveries_cannot_be_combined_across_a_counter_reset(self):
        rows = fixture()[:5]
        rows += [rows[-1], run(1, 1, 0, 0, 2), stop(1, 1, 1, 0, 3), run(501, 2, 1, 1, 5)]
        rows += [rows[-1]] * (64 - len(rows))
        text = log(rows).replace(line(6, rows[5]), line(6, rows[5], rows[6]))
        with self.assertRaisesRegex(ValueError, 'sample counter regressed at sample 7'):
            reconcile(captures(text, PROFILE))

    def test_counter_regression_after_three_cycles_is_rejected(self):
        for field, name in ((2, 'sample'), (3, 'timeout'), (4, 'recovery'), (6, 'safety action')):
            rows = fixture()
            last = list(rows[-1])
            last[field] -= 1
            rows[-1] = tuple(last)
            with self.subTest(counter=name), self.assertRaisesRegex(
                ValueError, f'{name} counter regressed at sample 64'
            ):
                reconcile(captures(log(rows), PROFILE))

    def test_forward_counter_wrap_remains_valid(self):
        fields = (2, 3, 4, 6)
        rows = [tuple((word - 2) & 0xFFFFFFFF if index in fields else word
                      for index, word in enumerate(row)) for row in fixture()]
        self.assertEqual(reconcile(captures(log(rows), PROFILE))['observed_recoveries'], 3)


if __name__ == '__main__':
    unittest.main()
