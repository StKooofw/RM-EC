import csv
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from imu_field_audit import UINT32_MAX, parse_snapshots, reconcile, sha256, verify_images

START = f'RMEC_IMU_V1 1 {UINT32_MAX - 8000} 5 0 2 1 80 2 512 {UINT32_MAX - 2} 1 4294967293 0 0 0 1'
END = 'RMEC_IMU_V1 2 3000 3005 0 2 1 70 2 512 450 1 450 2978 0 0 1'


class ImuFieldAuditTest(unittest.TestCase):
    def test_wrapped_time_and_sample_counter(self):
        rows = parse_snapshots(f'GDB notes\nRMEC_IMU_SKIP 1 (running)\n{START}\n{END}\n')
        report = reconcile(*rows, 10000)
        self.assertTrue(report['checks_pass'])
        self.assertEqual(report['window_ms'], 11001)
        self.assertEqual(report['new_samples'], 453)
        self.assertEqual(report['tilt_age_ms'], 22)

    def test_incomplete_or_invalid_capture(self):
        for bad in (START, f'{START}\n{END}\n{END}', f'{START}\n{END[:-2]} nan',
                    f'{START}\n{END.replace(" 512 ", " 0 ")}'):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse_snapshots(bad)
        with self.assertRaisesRegex(ValueError, 'too short'):
            reconcile(*parse_snapshots(f'{START}\n{END}'), 12000)
        with self.assertRaisesRegex(ValueError, 'backwards'):
            reconcile(*parse_snapshots(f'{START}\n{END.replace("3005", "4")}'), 10000)

    def test_physical_limits_report_as_separate_failures(self):
        before, after = parse_snapshots(f'{START}\n{END}')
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
            image.write_bytes(b'hex fixture')
            log.write_text(f'{START}\n{END}\n', encoding='utf-8')
            with manifest.open('w', encoding='utf-8', newline='') as data:
                writer = csv.writer(data)
                writer.writerow(('board', 'artifact', 'sha256', 'source', 'preset'))
                for artifact in (elf, image):
                    writer.writerow(('board_c', f'C:\\other-host\\{artifact.name}', sha256(artifact), 'a' * 40, 'release'))
            tool = Path(__file__).with_name('imu_field_audit.py')
            command = [sys.executable, str(tool), str(log), '--manifest', str(manifest),
                       '--board', 'board_c', '--elf', str(elf), '--hex', str(image)]
            valid = subprocess.run(command, capture_output=True, check=True, text=True)
            self.assertEqual(json.loads(valid.stdout)['raw_sha256'], sha256(log))
            self.assertEqual(verify_images(manifest, 'board_c', elf, image)['source'], 'a' * 40)
            image.write_bytes(b'wrong')
            invalid = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(invalid.returncode, 2)
            self.assertIn('manifest entry', invalid.stderr)


if __name__ == '__main__':
    unittest.main()
