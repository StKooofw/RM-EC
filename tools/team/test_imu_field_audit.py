import csv
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from imu_field_audit import UINT32_MAX, parse_snapshots, payload_sha256, reconcile, sha256, verify_images

START = f'1 {UINT32_MAX - 8000} 5 0 2 1 80 2 512 {UINT32_MAX - 2} 1 4294967293 0 0 0 1'
END = '2 3000 3005 0 2 1 70 2 512 450 1 450 2978 0 0 1'


FIXTURE = {'board': 'board_c', 'elf': {'sha256': 'b' * 64}, 'payload_sha256': 'c' * 64}


def snapshot(values, image=FIXTURE, session='d' * 32):
    return f"RMEC_IMU_V3 {session} {image['elf']['sha256']} {image['payload_sha256']} 100f6413 1024 {values}"


def snapshots(text):
    return parse_snapshots(text, FIXTURE)[0]


class ImuFieldAuditTest(unittest.TestCase):
    def test_wrapped_time_and_sample_counter(self):
        rows = snapshots(f'GDB notes\nRMEC_IMU_SKIP 1 (running)\n{snapshot(START)}\n{snapshot(END)}\n')
        report = reconcile(*rows, 10000)
        self.assertTrue(report['checks_pass'])
        self.assertEqual(report['window_ms'], 11001)
        self.assertEqual(report['new_samples'], 453)
        self.assertEqual(report['tilt_age_ms'], 22)

    def test_final_tilt_must_belong_to_capture_window(self):
        before, after = snapshots(f'{snapshot(START)}\n{snapshot(END)}')
        before['tick'] = 2960
        for change in (
            {'tilt_ms': 2959},  # Still fresh at the second snapshot.
            {'tilt_ms': 2960},  # Ordering within one millisecond is unknown.
            {'tilt_sequence': before['samples']},
            {'tilt_sequence': 452},  # Beyond the producer counter and its possible pending update.
        ):
            with self.subTest(change=change):
                report = reconcile(before, dict(after, **change), 1)
                self.assertTrue(report['checks']['fresh_unit_up_at_final_snapshot'])
                self.assertFalse(report['checks_pass'])
        # The sampler publishes the Topic before updating the debugger counter.
        report = reconcile(before, dict(after, tilt_sequence=451), 1)
        self.assertTrue(report['checks_pass'])

    def test_incomplete_or_invalid_capture(self):
        start, end = snapshot(START), snapshot(END)
        for bad in (start, f'{start}\n{end}\n{end}', f'{start}\n{end[:-2]} nan',
                    f'{START}\n{END.replace(" 512 ", " 0 ")}'):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                snapshots(bad)
        with self.assertRaisesRegex(ValueError, 'too short'):
            reconcile(*snapshots(f'{start}\n{end}'), 12000)
        with self.assertRaisesRegex(ValueError, 'backwards'):
            reconcile(*snapshots(f'{start}\n{end.replace("3005", "4")}'), 10000)

    def test_physical_limits_report_as_separate_failures(self):
        before, after = snapshots(f'{snapshot(START)}\n{snapshot(END)}')
        after.update(overruns=1, execution_ms=3, stack_free_words=0, tilt_ms=2900)
        checks = reconcile(before, after, 10000)['checks']
        for check in ('no_window_overruns', 'recorded_max_within_budget',
                      'stack_has_headroom_at_snapshot', 'fresh_unit_up_at_final_snapshot'):
            self.assertFalse(checks[check])
        after.update(tilt_ms=2990, up=[0, 0, 0.5])
        self.assertFalse(reconcile(before, after, 10000)['checks']['fresh_unit_up_at_final_snapshot'])

    def test_manifest_identity_and_cli(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            manifest, elf, image, log = (root / name for name in ('index.csv', 'a.elf', 'a.hex', 'gdb.log'))
            elf.write_bytes(b'elf fixture')
            image.write_text(':020000040800F2\n:080000000000000000000000F8\n:00000001FF\n', encoding='ascii')
            with manifest.open('w', encoding='utf-8', newline='') as data:
                writer = csv.writer(data)
                writer.writerow(('board', 'artifact', 'sha256', 'source', 'preset'))
                for artifact in (elf, image):
                    writer.writerow(('board_c', f'C:\\other-host\\{artifact.name}', sha256(artifact), 'a' * 40, 'release'))
            candidate = verify_images(manifest, 'board_c', elf, image)
            good = f'{snapshot(START, candidate)}\n{snapshot(END, candidate)}\n'
            log.write_text(good, encoding='utf-8')
            tool = Path(__file__).with_name('imu_field_audit.py')
            command = [sys.executable, str(tool), str(log), '--manifest', str(manifest),
                       '--board', 'board_c', '--elf', str(elf), '--hex', str(image)]
            valid = subprocess.run(command, capture_output=True, check=True, text=True)
            self.assertEqual(json.loads(valid.stdout)['raw_sha256'], sha256(log))
            cases = (
                ('different loaded ELF', good.replace(candidate['elf']['sha256'], '8' * 64), 'loaded ELF'),
                ('different target contents', good.replace(candidate['payload_sha256'],
                 payload_sha256([(0x08000000, bytes(7) + b'\x01')])), 'Flash payload'),
                ('opposite board', good.replace('100f6413', '10016483'), 'target MCU'),
                ('legacy unbound', f'RMEC_IMU_V1 {START}\nRMEC_IMU_V1 {END}', 'connection-bound'),
                ('legacy process-only', good.replace('RMEC_IMU_V3', 'RMEC_IMU_V2'), 'connection-bound'),
                ('spliced debugger sessions', f'{snapshot(START, candidate)}\n{snapshot(END, candidate, "e" * 32)}', 'different GDB sessions'),
            )
            for name, data, expected in cases:
                with self.subTest(case=name):
                    log.write_text(data, encoding='utf-8')
                    rejected = subprocess.run(command, capture_output=True, text=True)
                    self.assertEqual(rejected.returncode, 2)
                    self.assertIn(expected, rejected.stderr)
            log.write_text(good, encoding='utf-8')
            self.assertEqual(verify_images(manifest, 'board_c', elf, image)['source'], 'a' * 40)
            image.write_bytes(b'wrong')
            invalid = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(invalid.returncode, 2)
            self.assertIn('manifest entry', invalid.stderr)

    def test_equal_hex_payload_is_disambiguated_by_the_debug_elf(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            manifest, elf, image = (root / name for name in ('index.csv', 'debug.elf', 'renamed.hex'))
            elf.write_bytes(b'debug elf fixture')
            image.write_text(':020000040800F2\n:080000000000000000000000F8\n:00000001FF\n', encoding='ascii')
            source = 'a' * 40
            debug_elf = ('board_c', 'debug.elf', sha256(elf), source, 'release-symbols')
            debug_hex = ('board_c', 'debug.hex', sha256(image), source, 'release-symbols')
            primary_hex = ('board_c', 'release.hex', sha256(image), source, 'release')

            def write(rows):
                with manifest.open('w', encoding='utf-8-sig', newline='') as stream:
                    writer = csv.writer(stream)
                    writer.writerow(('board', 'artifact', 'sha256', 'commit', 'preset'))
                    writer.writerows(rows)

            write((debug_elf, primary_hex, debug_hex))
            self.assertEqual(verify_images(manifest, 'board_c', elf, image)['preset'], 'release-symbols')
            for other_hex in (primary_hex, (*debug_hex[:3], 'b' * 40, 'release-symbols'),
                              ('dmmc02', *debug_hex[1:])):
                write((debug_elf, other_hex))
                with self.assertRaisesRegex(ValueError, 'manifest entry.*hex'):
                    verify_images(manifest, 'board_c', elf, image)
            write((debug_elf, debug_hex, debug_hex))
            with self.assertRaisesRegex(ValueError, 'manifest entry.*hex'):
                verify_images(manifest, 'board_c', elf, image)
            write((debug_elf, (*debug_elf[:4], 'release'), debug_hex))
            with self.assertRaisesRegex(ValueError, 'manifest entry.*elf'):
                verify_images(manifest, 'board_c', elf, image)


if __name__ == '__main__':
    unittest.main()
