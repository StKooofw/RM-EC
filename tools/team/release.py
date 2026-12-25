import argparse
import csv
import hashlib
import io
import json
import re
import subprocess
import tempfile
import zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
SOURCE_LIST = 'tools/team/release-files.txt'
ARM = ('f407-bmi088-debug', 'dmmc02-bmi088-debug', 'f407-robot-debug', 'dmmc02-robot-debug',
       'f407-robot-release', 'dmmc02-robot-release', 'f407-rtos-release', 'dmmc02-rtos-release',
       'f407-can-bench-debug', 'dmmc02-can-bench-debug')

STANDARD_PRESETS = ('host-debug', *ARM)

MIXED = 'robot-bmi088'
MIXED_PROFILES = (
    ('board_c', 'f407', 'RMEC_BOARD_C_RTOS'),
    ('dmmc02', 'dmmc02', 'RMEC_DMMC02_RTOS'),
)
MIXED_OPTIONS = {'RMEC_BMI088_EXAMPLE', 'RMEC_CPU_PROFILE', 'RMEC_WHEELED_ROBOT'}
MIXED_FLAGS = ['-DRMEC_BMI088_EXAMPLE=ON']
RELEASE_SYMBOLS = '-DCMAKE_C_FLAGS_RELEASE=-O3 -DNDEBUG -g'


def mixed_variants(profiles):
    entries = profiles['entries']
    variants = []
    for board, prefix, rtos in MIXED_PROFILES:
        target = f'rmec_{board}_rtos_bmi088_example_robot'
        for config in ('Debug', 'Release'):
            matches = [entry for entry in entries if entry['board'] == board and
                       entry['config'] == config and entry['target'] == target and
                       set(entry['effective']) == MIXED_OPTIONS | {rtos}]
            if (len(matches) != 1 or matches[0]['mode'] != 'isolated' or matches[0]['status'] != 'allow' or
                    not re.fullmatch(r'sc-[0-9a-f]{12}', matches[0]['id'])):
                raise ValueError(f'{board} {config} mixed Robot BMI088 profile must be admitted and isolated')
            preset = f'{prefix}-robot-{config.lower()}'
            variant = {'board': board, 'config': config, 'target': target,
                       'preset': preset, 'profile': matches[0]['id'], 'output': f'{preset}-bmi088',
                       'options': MIXED_FLAGS.copy()}
            variants.append(variant)
            if config == 'Release':
                variants.append({**variant, 'output': f'{preset}-bmi088-symbols',
                                 'options': [*MIXED_FLAGS, RELEASE_SYMBOLS]})
    return variants


def verify_system_core_outputs(build, elf, variant):
    with (build / 'system-core-registration.tsv').open(encoding='utf-8', newline='') as stream:
        registrations = list(csv.DictReader(stream, delimiter='\t'))
    if len(registrations) != 1:
        raise ValueError(f'{build}: expected one System Core profile registration')
    registered = registrations[0]
    if registered.get('mode') != 'isolated' or registered.get('target') != elf.stem:
        raise ValueError(f'{build}: wrong System Core registration')
    if variant is not None and any(registered.get(key) != variant[key]
                                   for key in ('board', 'config', 'target', 'profile')):
        raise ValueError(f'{build}: wrong mixed System Core registration')
    profile = registered.get('profile', '')
    if not re.fullmatch(r'sc-[0-9a-f]{12}', profile):
        raise ValueError(f'{build}: invalid System Core profile')
    gate = build / 'system-core-gate'
    for stage in ('prelink', 'postlink'):
        report = json.loads((gate / f'{profile}-{stage}.json').read_text(encoding='utf-8'))
        if report.get('stage') != stage or any(report.get(key) != registered[key] for key in ('target', 'profile')):
            raise ValueError(f'{build}: wrong System Core {stage} report')
    for suffix in ('elf', 'map', 'hex'):
        artifact = Path(report[suffix]).resolve()
        if not artifact.is_relative_to(build.resolve()) or artifact != elf.parent.resolve() / f'{elf.stem}.{suffix}':
            raise ValueError(f'{build}: unexpected reported ARM artifact')
        checksum = sha(artifact.read_bytes())
        if report['sha256'].get(f'.{suffix}') != checksum:
            raise ValueError(f'{build}: {suffix} differs from the postlink report')


def rebuild_mixed(rebuild, variants):
    release_hex = {}
    for variant in variants:
        build = rebuild / 'out' / 'build' / variant['output']
        run('cmake', '--preset', variant['preset'], '-B', str(build), *variant['options'], cwd=rebuild)
        run('cmake', '--build', str(build), '--parallel', '2', cwd=rebuild)
        digest = verify_arm_artifacts(build, variant)
        if variant['config'] == 'Release':
            plain = release_hex.setdefault(variant['board'], digest)
            if digest != plain:
                raise ValueError(f"{variant['board']}: Release debug symbols changed the HEX payload")
        print(f"verified {variant['output']} HEX SHA-256 {digest}", flush=True)


def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def verify_arm_artifacts(build, variant=None):
    images = sorted(build.rglob('*.elf'))
    if len(images) != 1:
        raise ValueError(f'{build}: expected exactly one firmware ELF, found {len(images)}')
    elf = images[0]
    ihex = elf.with_suffix('.hex')
    for artifact in (elf, elf.with_suffix('.map'), ihex):
        if not artifact.is_file() or artifact.stat().st_size == 0:
            raise ValueError(f'{build}: missing or empty firmware artifact {artifact.name}')

    cache = (build / 'CMakeCache.txt').read_text(encoding='utf-8')
    objcopy = re.search(r'^CMAKE_OBJCOPY:FILEPATH=(.+)$', cache, re.MULTILINE)
    if objcopy is None or not Path(objcopy[1]).is_file():
        raise ValueError(f'{build}: CMake objcopy is unavailable')
    expected = ihex.read_bytes()
    with tempfile.TemporaryDirectory(prefix='rmec-hex-') as scratch:
        exported = Path(scratch) / 'firmware.hex'
        run(objcopy[1], '-O', 'ihex', str(elf), str(exported), cwd=build)
        if exported.read_bytes() != expected:
            raise ValueError(f'{build}: firmware HEX differs from the ELF re-export')
    verify_system_core_outputs(build, elf, variant)
    return sha(expected)


def source_names(data):
    for name in data.decode('utf-8').splitlines():
        path = PurePosixPath(name)
        if path.is_absolute() or '..' in path.parts or '\\' in name or ':' in name:
            raise ValueError(f'invalid source path: {name}')
        yield name


def worktree_sources():
    for name in source_names((ROOT / SOURCE_LIST).read_bytes()):
        path = PurePosixPath(name)
        files = [ROOT/name, *(ROOT/parent for parent in path.parents)]
        if not files[0].is_file() or any(p.is_symlink() or getattr(p, 'is_junction', lambda: False)() for p in files):
            raise ValueError(f'missing or linked source file: {name}')
        yield name, files[0].read_bytes()


def committed_sources(revision):
    git = ['git', '--no-replace-objects']
    head = subprocess.check_output(
        [*git, 'rev-parse', '--verify', '--end-of-options', f'{revision}^{{commit}}'], cwd=ROOT, text=True,
    ).strip()
    entries = subprocess.check_output([*git, 'ls-tree', '-rz', '--full-tree', head], cwd=ROOT)
    blobs = {}
    for entry in entries.rstrip(b'\0').split(b'\0'):
        if entry:
            info, path = entry.split(b'\t', 1)
            mode, kind, oid = info.split()
            if kind == b'blob' and mode in (b'100644', b'100755'):
                blobs[path] = oid

    def regular_blob(name):
        oid = blobs.get(name.encode('utf-8'))
        if oid is None:
            raise ValueError(f'{head}: missing or linked source file: {name}')
        return oid

    list_oid = regular_blob(SOURCE_LIST)
    source_list = subprocess.check_output([*git, 'cat-file', 'blob', list_oid.decode('ascii')], cwd=ROOT)
    objects = {name: regular_blob(name) for name in source_names(source_list)}
    data = subprocess.check_output(
        [*git, 'cat-file', '--batch'], input=b''.join(oid + b'\n' for oid in objects.values()), cwd=ROOT,
    )
    files = {}
    with io.BytesIO(data) as stream:
        for name, oid in objects.items():
            header = stream.readline().split()
            if len(header) != 3 or header[:2] != [oid, b'blob']:
                raise ValueError(f'{head}: unexpected Git object for {name}')
            size = int(header[2])
            body = stream.read(size)
            if len(body) != size or stream.read(1) != b'\n':
                raise ValueError(f'{head}: incomplete Git blob for {name}')
            files[name] = body
    return head, files


def pack(output, version, robot_bmi088=False, commit=None):
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]{0,63}', version):
        raise ValueError('invalid version')
    if commit is None:
        head = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
        files = dict(worktree_sources())
        source = 'working-tree'
        toolchain = (ROOT / 'tools/team/toolchain.json').read_bytes()
    else:
        head, files = committed_sources(commit)
        source = 'git-commit'
        toolchain = files['tools/team/toolchain.json']
    manifest = {'version': version, 'git_base': head, 'source': source,
                'toolchain': json.loads(toolchain),
                'presets': list(STANDARD_PRESETS), 'sha256': {k: sha(v) for k,v in files.items()}}
    if robot_bmi088:
        profiles = json.loads(files['tools/team/system-core-profiles.json'])
        manifest.update(recipe=MIXED, arm_variants=mixed_variants(profiles))
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as stream:
        temporary = Path(stream.name)
    try:
        with zipfile.ZipFile(temporary, 'w') as archive:
            for name, data in sorted({**files, 'RMEC-MANIFEST.json': json.dumps(manifest, indent=2).encode()}.items()):
                archive.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED)
        temporary.replace(output)
    finally:
        temporary.unlink(missing_ok=True)
    output.with_suffix(output.suffix+'.sha256').write_text(sha(output.read_bytes())+'  '+output.name+'\n', encoding='ascii')


def verify(package, rebuild, host_only=False, check_commit=None):
    expected = package.with_suffix(package.suffix+'.sha256').read_text().split()[0]
    if sha(package.read_bytes()) != expected:
        raise ValueError('archive SHA-256 mismatch')
    with zipfile.ZipFile(package) as archive:
        manifest = json.loads(archive.read('RMEC-MANIFEST.json'))
        names = archive.namelist()
        if len(names) != len(set(names)) or set(names) != set(manifest['sha256']) | {'RMEC-MANIFEST.json'}:
            raise ValueError('archive manifest mismatch')
        for name, digest in manifest['sha256'].items():
            if '\\' in name or ':' in name or PurePosixPath(name).is_absolute() or '..' in PurePosixPath(name).parts or sha(archive.read(name)) != digest:
                raise ValueError(f'invalid archive path or digest: {name}')
        if check_commit is not None:
            head, files = committed_sources(check_commit)
            if manifest.get('source') != 'git-commit' or manifest.get('git_base') != head:
                raise ValueError(f'source archive is not bound to Git commit {head}')
            if manifest['sha256'] != {name: sha(body) for name, body in files.items()}:
                raise ValueError(f'source files differ from Git commit {head}')
            if manifest.get('toolchain') != json.loads(files['tools/team/toolchain.json']):
                raise ValueError(f'toolchain metadata differs from Git commit {head}')
            if manifest.get('presets') != list(STANDARD_PRESETS):
                raise ValueError('standard presets do not match the release build recipe')
            print(f'verified Git commit {head}', flush=True)
        variants = []
        if 'recipe' in manifest or 'arm_variants' in manifest:
            if manifest.get('recipe') != MIXED:
                raise ValueError('unknown source archive build recipe')
            variants = mixed_variants(json.loads(archive.read('tools/team/system-core-profiles.json')))
            if manifest.get('arm_variants') != variants:
                raise ValueError('mixed Robot BMI088 build recipe does not match the archived System Core profiles')
        print(f"verified {manifest['version']}, {len(names)} files", flush=True)
        if rebuild is None:
            return
        rebuild.mkdir(parents=True)
        archive.extractall(rebuild)
    presets = STANDARD_PRESETS[:1] if host_only else STANDARD_PRESETS
    if not host_only:
        for dependency in ('board-c-deps', 'dmmc02-deps', 'dmmc02-freertos'):
            run('cmake', '-P', f'tools/setup/{dependency}.cmake', cwd=rebuild)
    for preset in presets:
        run('cmake','--preset',preset,cwd=rebuild)
        run('cmake','--build','--preset',preset,'--parallel','2',cwd=rebuild)
        if preset == 'host-debug':
            run('ctest', '--preset', preset, '--no-tests=error', cwd=rebuild)
        else:
            digest = verify_arm_artifacts(rebuild.resolve() / 'out' / 'build' / preset)
            print(f'verified {preset} HEX SHA-256 {digest}', flush=True)
    if variants and not host_only:
        rebuild_mixed(rebuild.resolve(), variants)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest='action', required=True)
    for action in ('pack','verify'):
        cmd = sub.add_parser(action)
        cmd.add_argument('archive', type=Path)
        if action == 'pack':
            cmd.add_argument('--version', required=True)
            cmd.add_argument('--commit', help='package the exact Git commit instead of the working tree')
            cmd.add_argument('--with-robot-bmi088', action='store_true',
                             help='record the dual-board mixed Robot/BMI088 build recipe')
        else:
            cmd.add_argument('--rebuild', type=Path)
            cmd.add_argument('--check-commit', help='compare archive sources with a trusted Git commit in this repository')
            cmd.add_argument('--host-only', action='store_true', help='rebuild and test Host without fetching board SDKs')
    args = parser.parse_args()
    if args.action == 'pack':
        pack(args.archive, args.version, args.with_robot_bmi088, commit=args.commit)
    else:
        if args.host_only and args.rebuild is None:
            parser.error('--host-only requires --rebuild')
        verify(args.archive, args.rebuild, args.host_only, check_commit=args.check_commit)
