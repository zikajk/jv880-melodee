"""Package the committed sources with the Melodee build. Never copy a ROM directory."""
import os
import subprocess
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

os.chdir(Path(__file__).resolve().parent)
if subprocess.check_output(['git', 'status', '--porcelain']):
    raise SystemExit('Build from a clean Git checkout first.')
commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip()
paths = subprocess.check_output(['git', 'ls-tree', '-r', '-z', '--name-only', commit]).decode().split('\0')
paths.remove('')
allowed = {'.cpp', '.c', '.h', '.inc', '.md', '.sh', '.json', '.lock', '.xml', '.txt', '.py', '.map'}
for name in paths:
    if name not in {'.gitignore', 'LICENSE', 'tools/fonts/RobotoCondensed.ttf', 'docs/split-glass.png'} and Path(name).suffix not in allowed:
        raise SystemExit('Unexpected source file: ' + name)

folder = 'sd88me - VST - JV-880/'
archive = Path('dist/JV880-Split-Glass-Melodee.zip')
archive.parent.mkdir(exist_ok=True)
with ZipFile(archive, 'w', compression=ZIP_DEFLATED) as z:
    for name in paths:
        data = subprocess.check_output(['git', 'cat-file', 'blob', f'{commit}:{name}'])
        z.writestr('source/' + name, data)
        if name == 'INSTALL.txt':
            z.writestr(name, data)
        if name in ('plugin.json', 'version.xml'):
            z.writestr(folder + name, data)
    z.write('build/sample-pages.json', folder + 'sample-pages.json')
    z.write('build/jv880-arm64.so', folder + 'VST/jv880-arm64.so')
    z.writestr(folder + 'jv880-roms/roms/expansions/', b'')
print(archive)
