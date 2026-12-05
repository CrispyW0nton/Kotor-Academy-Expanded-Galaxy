# -*- mode: python ; coding: utf-8 -*-


a = Analysis(
    ['kja_setup_app_v029e.py'],   # Setup v36 (Dec 5: = v35 + files compressed while they are installed on NTFS, movies stored once (engine kja_direct_setup_v020b.py), Install / Repair and the update helper write Setup's record before the launch check (kja_direct_update_v010q.py on kja_direct_setup_v015q.py), refuses to install while KOTOR II Steam Workshop items are subscribed, Full / Lite preset). Setup v35 (Dec 5: = v34 + Install / Repair fixes an install whose launcher update was stopped during its launch check). Setup v34 (Dec 5: = v33 with the v0.2.12 built-in mods list pinned at build time; Install / Repair, Finish and Verify on an updated install use that install's own file list and name any file only an update brought; when the launcher's record and Setup's own record disagree, the launcher's record decides if it names Setup's own list, otherwise Setup changes nothing and says so; the launcher's Setup copies (root and .kja-setup) refreshed when Setup is current); v027k = Setup v33 (Dec 5: install folder remembered from the first run, never the parent of an install; allocation-unit space check; rename retry); v027j = Setup v32; Setup v31 (Dec 5: kja-dl 0.1.11); v027h = Setup v30 (v0.2.8; file times left alone, .NET check; v29: originals from KOTORModSync's backup)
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
