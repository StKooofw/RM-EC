import argparse
import csv
import hashlib
import json
import re
import subprocess
import tempfile
import zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
ARM = ('f407-bmi088-debug', 'dmmc02-bmi088-debug', 'f407-robot-debug', 'dmmc02-robot-debug',
       'f407-robot-release', 'dmmc02-robot-release', 'f407-rtos-release', 'dmmc02-rtos-release',
       'f407-can-bench-debug', 'dmmc02-can-bench-debug')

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


def mixed_output_hashes(build, variant):
    with (build / 'system-core-registration.tsv').open(encoding='utf-8', newline='') as stream:
        registrations = list(csv.DictReader(stream, delimiter='\t'))
    if len(registrations) != 1:
        raise ValueError(f'{build}: expected one System Core profile registration')
    registered = registrations[0]
    if registered.get('mode') != 'isolated' or any(registered.get(key) != variant[key]
                                                   for key in ('board', 'config', 'target', 'profile')):
        raise ValueError(f'{build}: wrong mixed System Core registration')
    gate = build / 'system-core-gate'
    for stage in ('prelink', 'postlink'):
        report = json.loads((gate / f"{variant['profile']}-{stage}.json").read_text(encoding='utf-8'))
        if report.get('stage') != stage or any(report.get(key) != variant[key] for key in ('target', 'profile')):
            raise ValueError(f'{build}: wrong mixed System Core {stage} report')
    hashes = {}
    for suffix in ('elf', 'map', 'hex'):
        artifact = Path(report[suffix]).resolve()
        if not artifact.is_relative_to(build.resolve()) or artifact.name != f"{variant['target']}.{suffix}":
            raise ValueError(f'{build}: unexpected reported ARM artifact')
        checksum = sha(artifact.read_bytes())
        if report['sha256'].get(f'.{suffix}') != checksum:
            raise ValueError(f'{build}: {suffix} differs from the postlink report')
        hashes[suffix] = checksum
    return hashes


def rebuild_mixed(rebuild, variants):
    release_hex = {}
    for variant in variants:
        build = rebuild / 'out' / 'build' / variant['output']
        run('cmake', '--preset', variant['preset'], '-B', str(build), *variant['options'], cwd=rebuild)
        run('cmake', '--build', str(build), '--parallel', '2', cwd=rebuild)
        hashes = mixed_output_hashes(build, variant)
        if variant['config'] == 'Release':
            plain = release_hex.setdefault(variant['board'], hashes['hex'])
            if hashes['hex'] != plain:
                raise ValueError(f"{variant['board']}: Release debug symbols changed the HEX payload")
        print(f"verified {variant['output']} HEX SHA-256 {hashes['hex']}", flush=True)


def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def source_names():
    for name in (ROOT/'tools/team/release-files.txt').read_text(encoding='utf-8').splitlines():
        path = PurePosixPath(name)
        if path.is_absolute() or '..' in path.parts or '\\' in name or ':' in name:
            raise ValueError(f'invalid source path: {name}')
        files = [ROOT/name, *(ROOT/parent for parent in path.parents)]
        if not files[0].is_file() or any(p.is_symlink() or getattr(p, 'is_junction', lambda: False)() for p in files):
            raise ValueError(f'missing or linked source file: {name}')
        yield name


def pack(output, version, robot_bmi088=False):
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]{0,63}', version):
        raise ValueError('invalid version')
    head = subprocess.check_output(['git','rev-parse','HEAD'], cwd=ROOT, text=True).strip()
    files = {name: (ROOT/name).read_bytes() for name in source_names()}
    manifest = {'version': version, 'git_base': head, 'source': 'working-tree',
                'toolchain': json.loads((ROOT/'tools/team/toolchain.json').read_text()),
                'presets': ['host-debug', *ARM], 'sha256': {k: sha(v) for k,v in files.items()}}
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


def verify(package, rebuild, host_only=False):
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
    presets = ('host-debug',)
    if not host_only:
        for dependency in ('board-c-deps', 'dmmc02-deps', 'dmmc02-freertos'):
            run('cmake', '-P', f'tools/setup/{dependency}.cmake', cwd=rebuild)
        presets += ARM
    for preset in presets:
        run('cmake','--preset',preset,cwd=rebuild)
        run('cmake','--build','--preset',preset,'--parallel','2',cwd=rebuild)
        if preset == 'host-debug':
            run('ctest', '--preset', preset, '--no-tests=error', cwd=rebuild)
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
            cmd.add_argument('--with-robot-bmi088', action='store_true',
                             help='record the dual-board mixed Robot/BMI088 build recipe')
        else:
            cmd.add_argument('--rebuild', type=Path)
            cmd.add_argument('--host-only', action='store_true', help='rebuild and test Host without fetching board SDKs')
    args = parser.parse_args()
    if args.action == 'pack':
        pack(args.archive, args.version, args.with_robot_bmi088)
    else:
        if args.host_only and args.rebuild is None:
            parser.error('--host-only requires --rebuild')
        verify(args.archive, args.rebuild, args.host_only)
