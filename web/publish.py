"""Build a static Pages directory and a desktop-only source download."""
import argparse
import json
import plistlib
from functools import partial
from hashlib import sha256
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import shutil
import stat
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / 'site' / 'dist'
DIST = ROOT / 'dist'
VERSION = json.loads((ROOT / 'package.json').read_text(encoding='utf-8'))['version']
if not re.fullmatch(r'[1-9][0-9]{0,2}(?:\.(?:0|[1-9][0-9]{0,2})){2}', VERSION):
    raise ValueError('Release version must match the desktop update format')
SOURCE = f'PokeTrail-{VERSION}-Source.zip'
REPOSITORY = 'https://github.com/KAHAX/PokeTrail'
BINARIES = tuple(f'PokeTrail-{VERSION}-{kind}.zip' for kind in ('Windows', 'macOS'))
PREVIOUS_SOURCE = 'PokeTrail-2.3.5-Source.zip'
# Include the six resources and the macOS thumbnails, never the entire checkout.
DESKTOP = (
    'README.md', 'assets/*.pet', 'checks/posters/mini[0-5].png', 'docs/*.txt',
    'engine/*.cmd', 'engine/*.cpp', 'engine/*.hpp', 'engine/*.rc', 'engine/*.ico',
    'engine/*.manifest', 'engine/*.py', 'mac/*.h', 'mac/*.mm', 'mac/*.sh',
    'mac/*.ps1', 'mac/*.py', 'portable/*.hpp', 'portable/models/*.ptm',
    'source/*.py', 'source/*.cmd', 'source/*.cpp',
)
PUBLIC = (
    'index.html', 'style.css', 'site.js', 'art/*.png', 'art/*.svg', 'art/*.ico',
    'lib/*.js', 'lib/*.wasm', 'models/*.ptm', 'fonts/*.woff2', 'fonts/*-LICENSE.txt',
    'download/update-v1.bin', *('download/' + name for name in BINARIES),
)
TEXT_SOURCE = {'.cmd', '.cpp', '.h', '.hpp', '.manifest', '.md', '.mm',
               '.ps1', '.py', '.rc', '.sh', '.txt'}


def tracked_files():
    """Keep untracked local files out of builds made from a Git checkout."""
    if not (ROOT / '.git').exists():
        return None
    index = subprocess.check_output(['git', 'ls-files', '--cached', '-z'], cwd=ROOT)
    return {Path(name) for name in index.decode('utf-8').split('\0') if name}


def collect(root, patterns, tracked):
    for pattern in patterns:
        matches = sorted(p for p in root.glob(pattern)
                         if tracked is None or p.relative_to(ROOT) in tracked)
        if not matches:
            raise FileNotFoundError(pattern)
        for path in matches:
            rel = path.relative_to(root)
            if (not path.is_file() or path.resolve() != path or
                    any(part.startswith('.') for part in rel.parts)):
                raise ValueError(f'Unexpected file: {rel}')
            yield rel


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def make_source(output, tracked):
    files = sorted(collect(ROOT, DESKTOP, tracked), key=lambda p: p.as_posix())
    required = {'engine/build.cmd', 'engine/main.cpp', 'engine/version.hpp', 'engine/update.hpp',
                'engine/dizzy.hpp', 'engine/wait.hpp', 'engine/busycheck.hpp', 'mac/pinfilter.h', 'mac/main.mm', 'mac/build-mac.sh',
                'mac/bundle.py', 'mac/build-cross.ps1', 'mac/validate.py'}
    required.update({'engine/manifest.hpp', 'engine/publisher.hpp', 'engine/install.hpp', 'mac/update.h'})
    required.update({'engine/breath.hpp', 'engine/continuity.hpp', 'engine/layercheck.hpp', 'engine/menucheck.hpp'})
    required.update(f'assets/{n:03d}.pet' for n in (1, 4, 7, 25, 129, 151))
    required.update(f'portable/models/{i}.ptm' for i in range(6))
    required.update(f'checks/posters/mini{i}.png' for i in range(6))
    missing = required.difference(rel.as_posix() for rel in files)
    if missing:
        raise ValueError(f'Missing desktop build inputs: {sorted(missing)}')
    with zipfile.ZipFile(output, 'w') as archive:
        for rel in files:
            info = zipfile.ZipInfo('PokeTrail/' + rel.as_posix(), (2026, 12, 28, 0, 0, 0))
            info.create_system = 3
            mode = 0o755 if rel.suffix == '.sh' else 0o644
            info.external_attr = (stat.S_IFREG | mode) << 16
            data = (ROOT / rel).read_bytes()
            if rel.suffix in TEXT_SOURCE:
                data = data.replace(b'\r\n', b'\n')
                if rel.suffix == '.cmd':
                    data = data.replace(b'\n', b'\r\n')
            archive.writestr(info, data, zipfile.ZIP_DEFLATED, compresslevel=6)
    print(f'Desktop sources: {len(files)} files, {output.stat().st_size:,} bytes')


def build():
    tracked = tracked_files()
    if DIST.resolve() != DIST or DIST.parent != ROOT:
        raise ValueError('Refusing to replace a linked directory')
    if DIST.exists():
        if any(DIST.iterdir()) and not any((DIST / 'download' / name).is_file()
                                           for name in (SOURCE, PREVIOUS_SOURCE, 'PokeTrail-2.3.4-Source.zip', 'PokeTrail-2.3.3-Source.zip', 'PokeTrail-2.3.2-Source.zip', 'PokeTrail-2.3.1-Source.zip', 'PokeTrail-2.3.0-Source.zip', 'PokeTrail-2.2.1-Source.zip', 'PokeTrail-2.2.0-Source.zip', 'PokeTrail-2.1.1-Source.zip', 'PokeTrail-2.1.0-Source.zip', 'PokeTrail-2.0-Source.zip', 'PokeTrail-2.0.1-Source.zip')):
            raise ValueError('dist/ contains unrecognized files. Move it before building.')
        shutil.rmtree(DIST)
    downloads = DIST / 'download'
    downloads.mkdir(parents=True)
    make_source(downloads / SOURCE, tracked)
    for rel in collect(SITE, PUBLIC, tracked):
        (DIST / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(SITE / rel, DIST / rel)
    for i in range(6):
        for rel in (f'models/{i}.ptm', f'art/mini{i}.png', f'art/pose{i}.png'):
            if not (DIST / rel).is_file():
                raise FileNotFoundError(rel)
    expected = (SITE / 'download/SHA256SUMS.txt').read_text(encoding='ascii').splitlines()
    checks = []
    for name in (*BINARIES, SOURCE):
        path = downloads / name
        line = f'{digest(path)}  {name}'
        if name != SOURCE and line not in expected:
            raise ValueError(f'Wrong SHA-256: {name}')
        with zipfile.ZipFile(path) as archive:
            if archive.testzip() is not None:
                raise ValueError(f'Invalid ZIP: {name}')
            if name == BINARIES[0]:
                exe = archive.read('PokeTrail/PokeTrail.exe')
                if not exe.startswith(b'MZ') or (VERSION + '\0').encode('utf-16le') not in exe:
                    raise ValueError('Windows version mismatch')
                (downloads / f'PokeTrail-{VERSION}.exe').write_bytes(exe)
            elif name == BINARIES[1]:
                info = plistlib.loads(archive.read('PokeTrail.app/Contents/Info.plist'))
                if info['CFBundleShortVersionString'] != VERSION:
                    raise ValueError('Mac version mismatch')
        checks.append(line)
    # The updater uses the very same executable that is inside the public ZIP.
    subprocess.run(['node', str(ROOT / 'web/verify-update.mjs'), str(downloads), VERSION], check=True)
    # Announce a release only when both matching bundles have passed.
    (DIST / 'version.txt').write_bytes((VERSION + '\n').encode('ascii'))
    (DIST / '_headers').write_bytes(
        b'/version.txt\n  Cache-Control: no-store, max-age=0\n  X-Content-Type-Options: nosniff\n'
        b'/download/update-v1.bin\n  Cache-Control: no-store, max-age=0\n  X-Content-Type-Options: nosniff\n')
    (downloads / 'SHA256SUMS.txt').write_bytes(('\n'.join(checks) + '\n').encode('ascii'))
    # Old bookmarks and cached copies of the page should offer the fixed build.
    (DIST / '_redirects').write_text(
        f'/download/PokeTrail-2.0-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.0.1-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.0-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.0-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.0.1-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.1.0-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.1.0-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.1.0-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.1.1-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.1.1-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.1.1-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.2.0-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.2.0-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.2.0-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.2.1-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.2.1-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.2.1-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.3.0-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.3.0-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.3.0-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.3.1-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.3.1-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.3.1-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.3.2-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.3.2-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.3.2-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.3.3-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.3.3-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.3.3-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.3.4-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.3.4-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/PokeTrail-2.3.4-Source.zip /download/{SOURCE} 302\n'
        f'/download/PokeTrail-2.3.5-Windows.zip /download/{BINARIES[0]} 302\n'
        f'/download/PokeTrail-2.3.5-macOS.zip /download/{BINARIES[1]} 302\n'
        f'/download/{PREVIOUS_SOURCE} /download/{SOURCE} 302\n',
        encoding='ascii', newline='\n')
    html = (DIST / 'index.html').read_text(encoding='utf-8')
    urls = re.findall(r'(?:src|href)="([^"#]+)"', html)
    # The visible source link opens GitHub. Keep the local source archive for
    # the offline bundle and older bookmarks.
    source_link = re.search(r'<a\b[^>]*\bclass="source-link"[^>]*>', html)
    if (not source_link or f'href="{REPOSITORY}"' not in source_link[0]
            or re.search(r'\sdownload\b', source_link[0])):
        raise ValueError('The footer source link must open the GitHub repository')
    for name in BINARIES:
        if 'download/' + name not in urls:
            raise ValueError(f'Missing download link: {name}')
    for url in urls:
        if not url.startswith('https://') and not (DIST / url).is_file():
            raise FileNotFoundError(url)
    for path in DIST.rglob('*'):
        if path.is_file() and path.stat().st_size > 25 * 1024 * 1024:
            raise ValueError(f'File exceeds the Pages size limit: {path.name}')
    print('Ready: dist/ (Windows, macOS, desktop source ZIPs and SHA-256 checked)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serve', action='store_true')
    parser.add_argument('--port', type=int, default=8765)
    args = parser.parse_args()
    build()
    if args.serve:
        SimpleHTTPRequestHandler.extensions_map['.wasm'] = 'application/wasm'
        handler = partial(SimpleHTTPRequestHandler, directory=str(DIST))
        with ThreadingHTTPServer(('127.0.0.1', args.port), handler) as server:
            print(f'PokéTrail: http://127.0.0.1:{args.port}/', flush=True)
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
