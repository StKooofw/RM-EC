import json
import subprocess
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


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args], text=True).strip()


def commit_repository(root):
    git(root, 'add', 'root.txt', 'tools')
    git(root, '-c', 'user.name=Release Fixture', '-c', 'user.email=fixture@example.invalid', 'commit', '-qm', 'fixture')
    return git(root, 'rev-parse', 'HEAD')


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

    def test_commit_package_uses_the_selected_tree_after_worktree_changes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            repository(root)
            git(root, 'init', '-q')
            git(root, 'config', 'core.autocrlf', 'false')
            revision = commit_repository(root)
            original, repeat, snapshot = (root / name for name in ('original.zip', 'repeat.zip', 'snapshot.zip'))
            with patch.object(release, 'ROOT', root):
                release.pack(original, 'committed', commit=revision, robot_bmi088=True)
                (root / 'root.txt').write_bytes(b'another commit')
                checkout = commit_repository(root)
                (root / 'root.txt').write_bytes(b'a staged change')
                git(root, 'add', 'root.txt')
                (root / 'root.txt').write_bytes(b'an unstaged change')
                (root / 'local.txt').write_bytes(b'an untracked file')
                (root / release.SOURCE_LIST).write_text(
                    'local.txt\ntools/team/toolchain.json\n', encoding='utf-8',
                )
                git(root, 'replace', revision, checkout)
                release.pack(repeat, 'committed', commit=revision, robot_bmi088=True)
                release.pack(snapshot, 'snapshot')
                release.verify(repeat, None, check_commit=revision)
                with self.assertRaisesRegex(ValueError, 'not bound'):
                    release.verify(repeat, None, check_commit=checkout)
                with self.assertRaisesRegex(ValueError, 'not bound'):
                    release.verify(snapshot, None, check_commit=checkout)
            self.assertEqual(original.read_bytes(), repeat.read_bytes())
            self.assertEqual(archive_manifest(repeat)['source'], 'git-commit')
            self.assertEqual(archive_manifest(repeat)['git_base'], revision)
            with zipfile.ZipFile(repeat) as archive:
                self.assertEqual(archive.read('root.txt'), b'fixture')
                self.assertNotIn('local.txt', archive.namelist())

    def test_commit_package_rejects_a_linked_source_entry(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            repository(root)
            git(root, 'init', '-q')
            revision = commit_repository(root)
            blob = git(root, 'rev-parse', f'{revision}:root.txt')
            git(root, 'update-index', '--cacheinfo', f'120000,{blob},root.txt')
            git(root, '-c', 'user.name=Release Fixture', '-c', 'user.email=fixture@example.invalid',
                'commit', '-qm', 'linked source')
            package = root / 'linked.zip'
            with patch.object(release, 'ROOT', root):
                with self.assertRaisesRegex(ValueError, 'missing or linked source file: root.txt'):
                    release.pack(package, 'linked', commit='HEAD')
            self.assertFalse(package.exists())

    def test_check_commit_rejects_a_self_consistent_archive_with_changed_sources(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            repository(root)
            git(root, 'init', '-q')
            revision = commit_repository(root)
            original, changed = root / 'original.zip', root / 'changed.zip'
            with patch.object(release, 'ROOT', root):
                release.pack(original, 'original', commit=revision)
                with zipfile.ZipFile(original) as src, zipfile.ZipFile(changed, 'w') as dst:
                    body = b'new data'
                    manifest = archive_manifest(original)
                    manifest['sha256']['root.txt'] = release.sha(body)
                    dst.writestr('RMEC-MANIFEST.json', json.dumps(manifest))
                    for name in manifest['sha256']:
                        dst.writestr(name, body if name == 'root.txt' else src.read(name))
                changed.with_suffix('.zip.sha256').write_text(release.sha(changed.read_bytes()), encoding='ascii')
                release.verify(changed, None)
                rebuild = root / 'unpacked'
                with self.assertRaisesRegex(ValueError, 'source files differ'):
                    release.verify(changed, rebuild, check_commit=revision)
                self.assertFalse(rebuild.exists())

    def test_check_commit_rejects_incorrect_standard_presets_before_extraction(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            repository(root)
            git(root, 'init', '-q')
            revision = commit_repository(root)
            original, changed = root / 'original.zip', root / 'changed.zip'
            with patch.object(release, 'ROOT', root):
                release.pack(original, 'original', commit=revision)
                with zipfile.ZipFile(original) as src, zipfile.ZipFile(changed, 'w') as dst:
                    for name in src.namelist():
                        body = src.read(name)
                        if name == 'RMEC-MANIFEST.json':
                            manifest = json.loads(body)
                            manifest['presets'] = ['host-debug']
                            body = json.dumps(manifest).encode()
                        dst.writestr(name, body)
                changed.with_suffix('.zip.sha256').write_text(release.sha(changed.read_bytes()), encoding='ascii')
                rebuild = root / 'unpacked'
                with patch.object(release, 'run') as run:
                    with self.assertRaisesRegex(ValueError, 'standard presets do not match'):
                        release.verify(changed, rebuild, host_only=True, check_commit=revision)
                    run.assert_not_called()
                self.assertFalse(rebuild.exists())

    def test_rejects_release_symbols_that_change_payload(self):
        variants = release.mixed_variants(profiles())
        with patch.object(release, 'run'), patch.object(release, 'verify_arm_artifacts',
                                                       side_effect=['debug', 'release', 'changed']):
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
            objcopy = build / 'arm-none-eabi-objcopy'
            objcopy.touch()
            (build / 'CMakeCache.txt').write_text(f'CMAKE_OBJCOPY:FILEPATH={objcopy}\n', encoding='utf-8')

            def reexport(*args, cwd):
                Path(args[-1]).write_bytes(b'hex')

            with patch.object(release, 'run', side_effect=reexport):
                self.assertEqual(release.verify_arm_artifacts(build), hashes['.hex'])
                for suffix in ('elf', 'map'):
                    artifact = Path(report[suffix])
                    artifact.write_bytes(b'wrong build')
                    with self.subTest(suffix=suffix), self.assertRaisesRegex(ValueError, 'differs from the postlink'):
                        release.verify_arm_artifacts(build)
                    artifact.write_bytes(suffix.encode())
                other_map = build / 'other' / Path(report['map']).name
                other_map.parent.mkdir()
                other_map.write_bytes(b'map')
                postlink = gate / f"{variant['profile']}-postlink.json"
                original = postlink.read_bytes()
                postlink.write_text(json.dumps({**json.loads(original), 'map': str(other_map)}), encoding='utf-8')
                with self.assertRaisesRegex(ValueError, 'unexpected reported ARM artifact'):
                    release.verify_arm_artifacts(build)
                postlink.write_bytes(original)
                self.assertEqual(release.verify_arm_artifacts(build, variant), hashes['.hex'])
                with self.assertRaisesRegex(ValueError, 'wrong mixed System Core registration'):
                    release.verify_arm_artifacts(build, {**variant, 'board': 'other'})
                Path(report['hex']).write_text('modified', encoding='ascii')
                with self.assertRaisesRegex(ValueError, 'differs from the ELF re-export'):
                    release.verify_arm_artifacts(build, variant)

    def test_rebuild_checks_standard_arm_artifacts(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            repository(root)
            package = root / 'candidate.zip'
            with patch.object(release, 'ROOT', root), patch.object(
                release.subprocess, 'check_output', return_value='a' * 40,
            ):
                release.pack(package, 'candidate')
            with patch.object(release, 'run'), patch.object(
                release, 'verify_arm_artifacts', side_effect=ValueError('missing firmware artifact'),
            ) as verify_artifacts:
                rebuilt = root / 'rebuilt'
                with self.assertRaisesRegex(ValueError, 'missing firmware artifact'):
                    release.verify(package, rebuilt)
                verify_artifacts.assert_called_once_with(rebuilt.resolve() / 'out' / 'build' / release.ARM[0])

    def test_reexport_rejects_missing_or_different_firmware(self):
        with tempfile.TemporaryDirectory() as tmp:
            build = Path(tmp)
            elf = build / 'test.elf'
            elf.write_bytes(b'ELF fixture')
            with self.assertRaisesRegex(ValueError, 'missing or empty firmware artifact test.map'):
                release.verify_arm_artifacts(build)
            elf.with_suffix('.map').write_bytes(b'MAP fixture')
            hex_file = elf.with_suffix('.hex')
            hex_file.write_bytes(b'HEX fixture')
            objcopy = build / 'arm-none-eabi-objcopy'
            objcopy.touch()
            (build / 'CMakeCache.txt').write_text(f'CMAKE_OBJCOPY:FILEPATH={objcopy}\n', encoding='utf-8')

            def reexport(tool, flag, fmt, source, target, *, cwd):
                self.assertEqual((tool, flag, fmt, source, cwd), (str(objcopy), '-O', 'ihex', str(elf), build))
                Path(target).write_bytes(b'HEX fixture')

            with patch.object(release, 'run', side_effect=reexport):
                hex_file.write_bytes(b'modified HEX')
                with self.assertRaisesRegex(ValueError, 'differs from the ELF re-export'):
                    release.verify_arm_artifacts(build)
            (build / 'extra.elf').touch()
            with self.assertRaisesRegex(ValueError, 'expected exactly one firmware ELF'):
                release.verify_arm_artifacts(build)


if __name__ == '__main__':
    unittest.main()
