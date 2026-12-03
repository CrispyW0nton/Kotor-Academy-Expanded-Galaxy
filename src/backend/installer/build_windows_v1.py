"""Freeze offline tools with the installed PyInstaller; always use a NEW output."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import zipfile

from installer.common_v1 import Refused, digest, no_links, write_json
from installer.release_v1 import ASSET_LIMIT


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    out = no_links(args.out).resolve()
    if out.exists():
        raise Refused('Version the output; existing builds are never overwritten')
    out.mkdir(parents=True)
    for name in ('temp', 'pyinstaller-cache'):
        (out / name).mkdir()
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1',
               PYINSTALLER_CONFIG_DIR=str(out / 'pyinstaller-cache'),
               TEMP=str(out / 'temp'), TMP=str(out / 'temp'))
    repo = Path(__file__).resolve().parents[1]
    scanner_import = (['--hidden-import', 'installer.modscan_v1']
                      if (repo / 'installer/modscan_v1.py').is_file() else [])
    trust = repo / 'installer/data/update_trust_v001.json'
    trust_data = ['--add-data', str(trust) + ':installer/data'] if trust.is_file() else []
    # onedir avoids one-file extraction and antivirus scanning at every launch.
    # No dependency download, signing credential or global Python change occurs.
    subprocess.run([sys.executable, '-B', '-m', 'PyInstaller', '--onedir', '--noupx',
                    '--name', 'KotorAcademy', '--distpath', str(out / 'dist'),
                    '--workpath', str(out / 'work'), '--specpath', str(out / 'spec'),
                    '--add-data', str(repo / 'installer/data/swtor_content_v001.json') + ':installer/data',
                    '--add-data', str(repo / 'installer/data/owned_content_v001.json') + ':installer/data', '--add-data', str(repo / 'installer/data/switch_emblem_v001.bmp') + ':installer/data', '--icon', str(repo / 'installer/data/app_v001.ico'),
                    '--exclude-module', 'PyQt5', '--exclude-module', 'PyQt6', '--exclude-module', 'PySide2', '--exclude-module', 'PySide6', '--exclude-module', 'numpy', '--exclude-module', 'scipy', '--exclude-module', 'pandas', '--exclude-module', 'matplotlib', '--exclude-module', 'PIL', '--exclude-module', 'cv2', '--exclude-module', 'IPython', '--exclude-module', 'pytest', '--exclude-module', 'tkinter', '--exclude-module', 'pythoncom', '--exclude-module', 'pywintypes', '--exclude-module', 'win32api', '--exclude-module', 'win32com', '--exclude-module', 'Pythonwin', '--exclude-module', 'setuptools', '--exclude-module', 'pkg_resources', '--hidden-import', 'psutil', '--hidden-import', 'sqlite3',
                    *trust_data, *scanner_import, '--paths', str(repo), str(repo / 'installer/frozen_entry_v1.py')],
                   cwd=repo, check=True, env=env)
    exe = out / 'dist/KotorAcademy/KotorAcademy.exe'
    subprocess.run([str(exe), '--help'], check=True)
    archive = out / 'KJA-Setup-tools-INTERNAL-v001.zip'
    with zipfile.ZipFile(archive, 'x', compression=zipfile.ZIP_DEFLATED) as z:
        for path in sorted((out / 'dist/KotorAcademy').rglob('*')):
            if path.is_file():
                z.write(path, 'KotorAcademy/' + path.relative_to(out / 'dist/KotorAcademy').as_posix())
    if archive.stat().st_size > ASSET_LIMIT:
        raise Refused('Frozen tools archive exceeds asset cap')
    with (out / 'SHA256SUMS').open('x', encoding='ascii', newline='\n') as stream:
        stream.write(digest(archive) + '  ' + archive.name + '\n')
    write_json(out / 'freeze_receipt.json', {'exe_sha256': digest(exe), 'archive_sha256': digest(archive),
               'archive_bytes': archive.stat().st_size, 'signed': False, 'release_ready': False,
               'validation': 'Frozen help smoke only; no game launch/install',
               'python': sys.version, 'layout': 'onedir; retain _internal beside the EXE'})
    print(str(archive))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
