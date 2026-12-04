# -*- mode: python ; coding: utf-8 -*-


a = Analysis(
    ['kja_setup_app_v025.py'],
    pathex=['.'],
    binaries=[],
    datas=[('kja-dl.exe', '.'), ('LICENSE-GPL-3.0.txt', '.'), ('THIRD_PARTY_NOTICES.md', '.'), ('GoldIcon_v004.ico', '.'), ('setup_lockup_440.png', '.')],
    hiddenimports=[],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[],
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
