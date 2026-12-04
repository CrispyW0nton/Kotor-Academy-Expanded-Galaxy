# Source code

Kotor Academy's own programs. They are licensed under GPL-2.0-or-later with the exception in [LICENSE-EXCEPTION.md](../LICENSE-EXCEPTION.md); see [LICENSE](../LICENSE).
Artwork, audio and game-derived files are not covered (see the main README).

| Folder | What it is | Built with |
|---|---|---|
| `launcher/` | The Kotor Academy launcher: Play, Configure, Check for Updates, Verify, bug reports. Launcher design, artwork and original audio by Thor110, adapted at his request. | .NET 9 SDK (Windows) |
| `setup/` | `KJA-Setup.exe`: installs Kotor Academy from your own games, the mod archives you downloaded, and our content pack. Every file is checked against its SHA-256. The upscaled cutscenes are optional: unticked or not downloaded, the game's original cutscenes are used. Current files: `kja_setup_app_v025.py` (window; v025 checks the signed `KJA_SETUP_LATEST.json` on the release when it starts and updates itself, and reads `KJA_MOD_SOURCES.json` there for mod pages that changed after the build), `kja_direct_setup_v015.py` (engine), `kja_direct_update_v010.py` (updater); older versions are kept for reference. | Python 3.14 + PyInstaller 6.19 |
| `downloader/` | `kja-dl.exe`, bundled in `KJA-Setup.exe` and run as a separate program: downloads the mod archives from their authors' pages and checks each file's SHA-256; files that need a click or a sign-in open in its own window. A page given as `<page>?changelog=<id>` pins the version the build uses. GPL-3.0-or-later; parts adapted from Wabbajack (see `downloader/THIRD_PARTY_NOTICES.md`). | .NET 9 SDK (Windows) |
| `backend/` | The installed backend (`KotorAcademy.exe`): starts a session, applies signed updates (delta-update), verifies files. | Python 3.14 + PyInstaller 6.19 |
| `bridge/` | The bridge (`kja-bridge-k2.dll`) loaded into each campaign: real-time combat, first person, space combat, the console and the other gameplay systems. See `bridge/BUILD.md`. | MSVC 14.44, x86 |
| `openjk/` | The modified OpenJK (Jedi Academy) runtime: engine and game library (GPL version 2 only). See `openjk/BUILD.md`. The renderer is in `openjk/renderer/`; the space combat runtime is under the written offer in `openjk/SOURCE_OFFER.md`. | MSVC, x64 |

The same OpenJK source also comes as `KJA_OpenJK_source_*.zip` with each release.

## Building

**Launcher**
```
dotnet publish launcher/src/Launcher.Wpf/Launcher.Wpf.csproj -c Release -o out/launcher
```

**Setup**
```
cd setup
pyinstaller KJA-Setup.spec
```
Put `kja-dl.exe` (built from `downloader/`), its `LICENSE-GPL-3.0.txt` and `THIRD_PARTY_NOTICES.md` next to the spec first; Setup bundles them.
Setup also needs `7z.exe` / `7z.dll` (7-Zip, LGPL) and `innoextract.exe` (zlib licence) next to it. They come in `KJA-tools.zip` on each release, with their licences.

**Backend**
```
cd backend
pyinstaller KotorAcademy.spec
```

## Updates and signatures

Updates are signed. The launcher and the backend only apply an update whose signature matches the release key's public half, which is built into them. The private key is not part of this repository.
