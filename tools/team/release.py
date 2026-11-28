import argparse
import hashlib
import json
import re
import shutil
import subprocess
import tempfile
import zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
ARM = ('f407-bmi088-debug', 'dmmc02-bmi088-debug', 'f407-robot-debug', 'dmmc02-robot-debug',
       'f407-robot-release', 'dmmc02-robot-release', 'f407-rtos-release', 'dmmc02-rtos-release',
       'f407-can-bench-debug', 'dmmc02-can-bench-debug')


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


def pack(output, version):
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]{0,63}', version):
        raise ValueError('invalid version')
    head = subprocess.check_output(['git','rev-parse','HEAD'], cwd=ROOT, text=True).strip()
    files = {name: (ROOT/name).read_bytes() for name in source_names()}
    manifest = {'version': version, 'git_base': head, 'source': 'working-tree',
                'toolchain': json.loads((ROOT/'tools/team/toolchain.json').read_text()),
                'presets': ['host-debug', *ARM], 'sha256': {k: sha(v) for k,v in files.items()}}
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


def verify(package, rebuild):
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
        print(f"verified {manifest['version']}, {len(names)} files", flush=True)
        if rebuild is None:
            return
        rebuild.mkdir(parents=True)
        archive.extractall(rebuild)
    for dependency in ('board-c-deps','dmmc02-deps','dmmc02-freertos'):
        run('cmake','-P',f'tools/setup/{dependency}.cmake',cwd=rebuild)
    for preset in ('host-debug', *ARM):
        run('cmake','--preset',preset,cwd=rebuild)
        run('cmake','--build','--preset',preset,'--parallel','2',cwd=rebuild)
        if preset == 'host-debug':
            run('ctest','--preset',preset,cwd=rebuild)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest='action', required=True)
    for action in ('pack','verify'):
        cmd = sub.add_parser(action)
        cmd.add_argument('archive', type=Path)
        if action == 'pack':
            cmd.add_argument('--version', required=True)
        else:
            cmd.add_argument('--rebuild', type=Path)
    args = parser.parse_args()
    if args.action == 'pack':
        pack(args.archive, args.version)
    else:
        verify(args.archive, args.rebuild)
