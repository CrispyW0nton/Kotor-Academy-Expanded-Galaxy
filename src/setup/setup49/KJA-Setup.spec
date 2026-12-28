# -*- mode: python ; coding: utf-8 -*-
# KJA Setup 49 (the KJA-Setup.exe on Nexus Mods, file version 49.0.0.0). Same Analysis / EXE options as the release build;
# only the paths are relative to this folder. See BUILD.md for the inputs that are not in this folder.
import os
from PyInstaller.utils.hooks import collect_submodules
HERE = os.path.abspath(SPECPATH)
DL = os.path.join(HERE, 'build_inputs', 'kja-dl')   # kja-dl 0.1.16, built from ../../downloader (see BUILD.md)
VC = os.path.join(HERE, 'build_inputs', 'vcredist')  # Microsoft Visual C++ 2015-2022 Redistributable (see BUILD.md)

a = Analysis(
    [os.path.join(HERE, 'kja_setup_app_v030.py')],
    pathex=[HERE, os.path.join(HERE, 'automerge_v001'), os.path.join(HERE, 'k1choose_v002p')],
    binaries=[],
    datas=[(os.path.join(VC, 'VC_redist.x86.exe'), '.'), (os.path.join(VC, 'VC_redist.x64.exe'), '.'),
           (os.path.join(HERE, 'assets', 'k1_selection_v002.json'), '.'),
           (os.path.join(DL, 'kja-dl.exe'), '.'), (os.path.join(HERE, '..', '..', 'downloader', 'LICENSE-GPL-3.0.txt'), '.'),
           (os.path.join(HERE, '..', '..', 'downloader', 'THIRD_PARTY_NOTICES.md'), '.'),
           (os.path.join(HERE, 'assets', 'GoldIcon_v004.ico'), '.'), (os.path.join(HERE, 'assets', 'setup_lockup_440.png'), '.'),
           (os.path.join(HERE, 'assets', 'PYKOTOR_LICENSE_LGPL-3.0.txt'), '.')],
    hiddenimports=collect_submodules('pykotor'),
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=['PyQt5', 'PyQt6', 'PySide2', 'PySide6', 'qtpy', 'OpenGL', 'OpenGL_accelerate', 'glm'],   # Setup is Tk; PyKotor imports without Qt / OpenGL
    noarchive=False,
    optimize=0,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    a.binaries,
    a.datas,
    [],
    name='KJA-Setup',
    version=os.path.join(HERE, 'setup49_version.txt'),
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=False,
    upx_exclude=[],
    runtime_tmpdir=None,
    console=False,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon=[os.path.join(HERE, 'assets', 'GoldIcon_v004.ico')],
)
