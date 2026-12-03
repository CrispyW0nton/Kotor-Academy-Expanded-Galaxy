# -*- mode: python ; coding: utf-8 -*-


a = Analysis(
    ['installer\\frozen_entry_v1.py'],
    pathex=['.'],
    binaries=[],
    datas=[('installer\\data\\swtor_content_v001.json', 'installer/data'), ('installer\\data\\owned_content_v001.json', 'installer/data'), ('installer\\data\\switch_emblem_v001.bmp', 'installer/data'), ('installer\\data\\update_trust_v001.json', 'installer/data')],
    hiddenimports=['psutil', 'sqlite3', 'installer.modscan_v1'],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=['PyQt5', 'PyQt6', 'PySide2', 'PySide6', 'numpy', 'scipy', 'pandas', 'matplotlib', 'PIL', 'cv2', 'IPython', 'pytest', 'tkinter', 'pythoncom', 'pywintypes', 'win32api', 'win32com', 'Pythonwin', 'setuptools', 'pkg_resources'],
    noarchive=False,
    optimize=0,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    [],
    exclude_binaries=True,
    name='KotorAcademy',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=False,
    console=True,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon=['installer\\data\\app_v001.ico'],
)
coll = COLLECT(
    exe,
    a.binaries,
    a.datas,
    strip=False,
    upx=False,
    upx_exclude=[],
    name='KotorAcademy',
)
