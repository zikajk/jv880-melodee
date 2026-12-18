"""Build and package only the committed sources, never a working ROM directory."""
import os
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

os.chdir(Path(__file__).resolve().parent)
if subprocess.check_output(['git', 'status', '--porcelain']):
    raise SystemExit('Build from a clean Git checkout first.')
commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip()
paths = subprocess.check_output(['git', 'ls-tree', '-r', '-z', '--name-only', commit]).decode().split('\0')[:-1]
allowed = {'.cpp', '.c', '.h', '.inc', '.md', '.sh', '.json', '.lock', '.xml', '.txt', '.py', '.map'}
assets = {'.gitignore', 'LICENSE', 'tools/fonts/RobotoCondensed.ttf', 'docs/split-glass.png'}
for name in paths:
    if name not in assets and Path(name).suffix not in allowed:
        raise SystemExit('Unexpected source file: ' + name)

folder = 'sd88me - VST - JV-880/'
archive = Path('dist/JV880-Split-Glass-Melodee.zip')
archive.parent.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=archive.parent) as tmp:
    root = Path(tmp).resolve()
    sources = {}
    for name in paths:
        data = subprocess.check_output(['git', 'cat-file', 'blob', f'{commit}:{name}'])
        sources[name] = data
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_bytes(data)
    for target in ('native', 'arm64'):
        subprocess.run(['bash', 'build.sh', target], cwd=root, check=True)
        if any((root / name).read_bytes() != data for name, data in sources.items()):
            raise SystemExit('Build changed the committed source. Regenerate and commit first.')
    lib = root / 'build/jv880-arm64.so'
    elf = lib.read_bytes()[:20]
    if elf[:6] != b'\x7fELF\x02\x01' or int.from_bytes(elf[18:20], 'little') != 183:
        raise SystemExit('Expected an ARM64 library.')
    dynamic = subprocess.check_output(['readelf', '-d', lib])
    if b'RUNPATH' in dynamic or b'RPATH' in dynamic:
        raise SystemExit('Unexpected runtime search path.')
    with ZipFile(root / archive.name, 'w', compression=ZIP_DEFLATED) as z:
        z.comment = commit.encode('ascii')
        for name, data in sources.items():
            z.writestr('source/' + name, data)
            if name == 'INSTALL.txt':
                z.writestr(name, data)
            if name in ('plugin.json', 'version.xml'):
                z.writestr(folder + name, data)
        z.write(root / 'build/sample-pages.json', folder + 'sample-pages.json')
        z.write(lib, folder + 'VST/jv880-arm64.so')
        z.writestr(folder + 'jv880-roms/roms/expansions/', b'')
    (root / archive.name).replace(archive)
print(archive, commit)
