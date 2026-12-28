# KJA Setup 49: source and build steps

This folder is the source of `KJA-Setup.exe` version 49 (file version 49.0.0.0), the Setup file on our Nexus Mods page.

- Released file (signed): SHA-256 `dfdc609184b616bc430b4458f73dc73d30f992cc0d19df79bc9d1cd16a078268`, 65,546,360 bytes.
- The same build before signing: SHA-256 `90d762975d08d8affa7a51007738e45b2406f86169ee8c04e59582e35bdf9f5e`, 65,532,370 bytes.
- The released file is signed (Authenticode) after the build, so its hash differs from a build of your own.
  A build of your own will also not be byte-identical to ours, because PyInstaller output depends on the machine.

## What is in this folder

- `kja_setup_app_v030.py`: the program (entry script). The other `kja_*.py` files, `automerge_v001/` and `k1choose_v002p/` are its modules.
- `KJA-Setup.spec`: the PyInstaller spec, the same options as our build, with relative paths.
- `setup49_version.txt`: the Windows file properties.
- `assets/`: the icon, the Setup picture, the KOTOR I mod list data (`k1_selection_v002.json`) and the PyKotor licence text.
- `requirements.txt`: the Python packages and versions of our build.

Compared with our build input, only comment and docstring wording was changed here: player names and internal ticket
numbers were replaced by neutral words. No code was changed.

## Inputs that are not in this folder

Put them under `build_inputs/` before building:

1. `build_inputs/kja-dl/kja-dl.exe`: the download helper kja-dl 0.1.16, our own program (GPL-3.0). Its source is
   `src/downloader` in this repository. Build it there with:

       dotnet publish KJA.Downloader.Cli -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:DebugType=none -p:DebugSymbols=false -o ./out

   and copy `out/kja-dl.exe`. It needs the .NET 9 SDK. Its licence and third-party notices are in `src/downloader`.
2. `build_inputs/vcredist/VC_redist.x86.exe` and `VC_redist.x64.exe`: the Microsoft Visual C++ 2015-2022
   Redistributable, from Microsoft (https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).
   Setup checks their SHA-256 before it runs them (`VC_REDIST` in `kja_direct_setup_v020c.py`); a different
   Microsoft version only needs those two values changed.

## Build

Windows 10 or 11, 64-bit, Python 3.14.0 (64-bit):

    python -m pip install -r requirements.txt
    python -m PyInstaller --clean --noconfirm KJA-Setup.spec

The result is `dist/KJA-Setup.exe`.

## Third-party programs and libraries packed into KJA-Setup.exe

- The Python 3.14 runtime and the packages in `requirements.txt`, packed by PyInstaller.
- PyKotor 2.3.1 (LGPL-3.0, licence text in `assets/`).
- Microsoft Visual C++ 2015-2022 Redistributable (Microsoft).
- kja-dl 0.1.16, our own program, see above.

Not packed: 7-Zip and innoextract. Setup uses them only if they are already installed (7-Zip in Program Files)
or placed in a `tools` folder beside Setup.
