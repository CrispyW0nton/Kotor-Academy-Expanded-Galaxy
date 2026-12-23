# Rebuilding the installer and runtime

The installer code is in Installer/. The exact installed PyKotor and utility
sources, including their LGPL license, are in PyKotor-source.zip. You may replace
or modify that library and rebuild the installer. The supplied tool code does
not restrict debugging such modifications. Third-party components retain their
own licenses; this statement does not grant rights to game or art assets.

Use Windows x64 with Python 3.14 and the versions in DEPENDENCIES.txt. Install
Installer/requirements.txt in a virtual environment. Extract PyKotor-source.zip
into a directory, then put that directory first in PYTHONPATH so PyInstaller uses
the supplied (or your modified) pykotor and utility packages. From Installer/ run:

```powershell
python -m PyInstaller --noconfirm --onedir --windowed --name "Install Basilisk" --exclude-module PyQt5 --exclude-module PyQt6 --exclude-module PySide2 --exclude-module PySide6 --exclude-module matplotlib --exclude-module scipy --exclude-module torch --exclude-module pytest --copy-metadata pykotor installer.py
```

Place the resulting executable and _internal directory beside this release's
data directory. The game data and manifest are separate from the frozen program.
CLI actions accept --game, --action check/install/uninstall, and --report.

Launcher/ contains the .NET launcher, derived from KotOR Patch Manager. Build it
with an installed .NET SDK: `dotnet publish -c Release -r win-x86 --self-contained true`.
The project enables single-file publishing; no .NET installation is needed on the
recipient computer. Keep the runtime DLL, configuration and launcher together in
the game directory. The source enforces the two qualified executable hashes.

Runtime/Patches contains the five adapters and their Common support code. Use
Visual Studio C++ x86 build tools. Run ../create-patch.bat from each adapter's own
directory. Runtime/src/KotorPatcher contains loader sources and vendor headers.
Runtime/lib supplies the SQLite header; rebuilding that loader additionally
requires an x86 SQLite import library. The distributed sqlite3.dll is public-domain
SQLite; see the library header's notice. DLL and executable SHA256 changes require
updating data/manifest.json before the installer will accept modified payloads.

The media and approved game assets are supplied in data/payload; editable DCC
project files and private test saves are not part of this source bundle.
