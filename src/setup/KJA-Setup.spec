# -*- mode: python ; coding: utf-8 -*-


a = Analysis(
    ['kja_setup_app_v029i.py'],   # Setup v37 (Dec 6: = v36 + the shortcut step stops after 25 seconds and Setup finishes anyway (engine kja_direct_setup_v020c.py)). Setup v36: kja_setup_app_v029e.py
    pathex=['.'],
    binaries=[],
    # builtin_provenance_v001.json: the built-in mods catalog of the release Setup serves (generated from that release's manifest;
    # kja_usermods_v002.py pins its SHA-256 in CATALOG_SHA256). It is not in this repository (24 MB); without it the Mods page
    # reports built-in mods as unavailable and everything else works.
    datas=[('k1_selection_v002.json', '.'), ('kja-dl.exe', '.'), ('LICENSE-GPL-3.0.txt', '.'), ('THIRD_PARTY_NOTICES.md', '.'), ('GoldIcon_v004.ico', '.'),
           ('setup_lockup_440.png', '.'), ('PYKOTOR_LICENSE_LGPL-3.0.txt', '.'), ('builtin_provenance_v001.json', '.')],
    hiddenimports=__import__('PyInstaller.utils.hooks', fromlist=['collect_submodules']).collect_submodules('pykotor'),
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=['PyQt5', 'PyQt6', 'PySide2', 'PySide6', 'qtpy', 'OpenGL', 'OpenGL_accelerate', 'glm'],   # Setup is Tk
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
    icon=['GoldIcon_v004.ico'],
)
