import json
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

import release


def profiles():
    return {'entries': [
        {'board': board, 'config': config, 'target': f'rmec_{board}_rtos_bmi088_example_robot',
         'effective': sorted(release.MIXED_OPTIONS | {rtos}), 'mode': 'isolated', 'status': 'allow',
         'id': f'sc-{index:012x}'}
        for index, (board, rtos, config) in enumerate(
            (board, rtos, config) for board, _, rtos in release.MIXED_PROFILES for config in ('Debug', 'Release'))
    ]}


def repository(root):
    tools = root / 'tools' / 'team'
    tools.mkdir(parents=True)
    files = {'root.txt': b'fixture', 'tools/team/toolchain.json': b'{}',
             'tools/team/system-core-profiles.json': json.dumps(profiles()).encode()}
    for name, data in files.items():
        (root / name).write_bytes(data)
    (tools / 'release-files.txt').write_text('\n'.join(files), encoding='utf-8')


def archive_manifest(package):
    with zipfile.ZipFile(package) as archive:
        return json.loads(archive.read('RMEC-MANIFEST.json'))


class MixedReleaseTests(unittest.TestCase):
    def test_pack_optional_recipe_and_verify_host_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            repository(root)
            default, mixed = root / 'base.zip', root / 'mixed.zip'
            with patch.object(release, 'ROOT', root), patch.object(release.subprocess, 'check_output', return_value='a' * 40):
                release.pack(default, 'base')
                release.pack(mixed, 'mixed', robot_bmi088=True)
            self.assertNotIn('recipe', archive_manifest(default))
            manifest = archive_manifest(mixed)
            self.assertEqual(manifest['recipe'], release.MIXED)
            variants = manifest['arm_variants']
            self.assertEqual(len(variants), 6)
            self.assertEqual(len({v['output'] for v in variants}), 6)
            self.assertEqual(sum(release.RELEASE_SYMBOLS in v['options'] for v in variants), 2)
            with patch.object(release, 'run') as run:
                release.verify(mixed, root / 'unpacked', host_only=True)
                self.assertEqual([call.args[0] for call in run.call_args_list], ['cmake', 'cmake', 'ctest'])

    def test_rejects_a_legacy_mixed_profile_and_forged_recipe(self):
        rejected = profiles()
        rejected['entries'][0]['mode'] = 'legacy'
        with self.assertRaisesRegex(ValueError, 'must be admitted and isolated'):
            release.mixed_variants(rejected)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            repository(root)
            original, tampered = root / 'original.zip', root / 'tampered.zip'
            with patch.object(release, 'ROOT', root), patch.object(release.subprocess, 'check_output', return_value='a' * 40):
                release.pack(original, 'original', robot_bmi088=True)
            with zipfile.ZipFile(original) as src, zipfile.ZipFile(tampered, 'w') as dst:
                for name in src.namelist():
                    body = src.read(name)
                    if name == 'RMEC-MANIFEST.json':
                        manifest = json.loads(body)
                        manifest['arm_variants'][0]['output'] = '../outside'
                        body = json.dumps(manifest).encode()
                    dst.writestr(name, body)
            tampered.with_suffix('.zip.sha256').write_text(release.sha(tampered.read_bytes()), encoding='ascii')
            with self.assertRaisesRegex(ValueError, 'recipe does not match'):
                release.verify(tampered, None)

    def test_rejects_release_symbols_that_change_payload(self):
        variants = release.mixed_variants(profiles())
        with patch.object(release, 'run'), patch.object(
            release, 'mixed_output_hashes', side_effect=[{'hex': 'debug'}, {'hex': 'release'}, {'hex': 'changed'}],
        ):
            with self.assertRaisesRegex(ValueError, 'symbols changed the HEX'):
                release.rebuild_mixed(Path.cwd(), variants)

    def test_checks_the_actual_gate_reports_and_artifact(self):
        variant = release.mixed_variants(profiles())[0]
        with tempfile.TemporaryDirectory() as tmp:
            build = Path(tmp)
            registration = 'profile\tboard\tconfig\ttarget\tmode\teffective\n'
            registration += '{profile}\t{board}\t{config}\t{target}\tisolated\tfixture\n'.format(**variant)
            (build / 'system-core-registration.tsv').write_text(registration, encoding='utf-8')
            gate = build / 'system-core-gate'
            gate.mkdir()
            report = {key: variant[key] for key in ('profile', 'target')}
            hashes = {}
            for suffix in ('elf', 'map', 'hex'):
                artifact = build / f"{variant['target']}.{suffix}"
                artifact.write_text(suffix, encoding='ascii')
                report[suffix] = str(artifact)
                hashes[f'.{suffix}'] = release.sha(artifact.read_bytes())
            for stage in ('prelink', 'postlink'):
                (gate / f"{variant['profile']}-{stage}.json").write_text(
                    json.dumps({**report, 'stage': stage, 'sha256': hashes}), encoding='utf-8',
                )
            self.assertEqual(release.mixed_output_hashes(build, variant)['hex'], hashes['.hex'])
            Path(report['hex']).write_text('modified', encoding='ascii')
            with self.assertRaisesRegex(ValueError, 'differs from the postlink report'):
                release.mixed_output_hashes(build, variant)


if __name__ == '__main__':
    unittest.main()
