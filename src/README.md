# Source code

Kotor Academy's own programs. They are licensed under GPL-2.0-or-later with the exception in [LICENSE-EXCEPTION.md](../LICENSE-EXCEPTION.md); see [LICENSE](../LICENSE).
Artwork, audio and game-derived files are not covered (see the main README).

| Folder | What it is | Built with |
|---|---|---|
| `launcher/` | The Kotor Academy launcher: Play, Configure, Check for Updates, Verify, bug reports. Launcher design, artwork and original audio by Thor110, adapted at his request. | .NET 9 SDK (Windows) |
| `setup/` | `KJA-Setup.exe`: installs Kotor Academy from your own games, the mod archives you downloaded, and our content pack. Every file is checked against its SHA-256. The upscaled cutscenes are optional: unticked or not downloaded, the game's original cutscenes are used. Current files: `kja_setup_app_v027i.py` (Setup v31: bundles kja-dl 0.1.11, whose download window opens a GitHub commit archive at that commit's page) and `kja_setup_app_v027h.py` (Setup v30; leaves the modified time of game files alone when it installs, which Microsoft Defender could flag; the .NET 9 check names the versions it finds; window; updates itself from the signed `KJA_SETUP_LATEST.json` on the release; Mods worker for the launcher; KOTOR I mods list; explains an install that stopped because the game's own files were changed by other mods; certificate check falls back to the bundled Mozilla root list, never off; `KJA-Setup.exe net-check` tests the connection), `kja_direct_setup_v019.py` (engine; same file-time fix; GOG variant; takes original game files a mod changed from KOTORModSync's own backup, `.modsync/last_good_backup.zip`), `kja_direct_update_v010p.py` + `kja_direct_setup_v015p.py` (updater and its engine, with the file-time fix), the mod manager `kja_usermods_v001.py` (add / remove / order mods, TSLPatcher mods through PyKotor), `kja_usermods_v002.py` (built-in mods), `kja_usermods_v003.py` + `kja_usermods_v001_automerge_v001.py` + `kja_automerge_v001.py` (combines a mod's table and dialogue changes with ours), `kja_k1_choose_v002.py` + `resolve_selection_v002.py` + `k1_selection_v002.json` (KOTOR I mods list). `KJA-Setup.spec` here still builds v025; v027 also bundles PyKotor (LGPL-3.0), certifi, the KOTOR I list and the built-in mods catalog made for each release. Older versions are kept for reference. | Python 3.14 + PyInstaller 6.19 |
| `downloader/` | `kja-dl.exe`, bundled in `KJA-Setup.exe` and run as a separate program: downloads the mod archives from their authors' pages and checks each file's SHA-256; files that need a click or a sign-in open in its own window. A page given as `<page>?changelog=<id>` pins the version the build uses. GPL-3.0-or-later; parts adapted from Wabbajack (see `downloader/THIRD_PARTY_NOTICES.md`). | .NET 9 SDK (Windows) |
| `backend/` | The installed backend (`KotorAcademy.exe`): starts a session, applies signed updates (delta-update), verifies files. Since v0.2.8 it updates with `kja_direct_update_v010p.py` + `kja_direct_setup_v015p.py`, which leave file times alone. | Python 3.14 + PyInstaller 6.19 |
| `bridge/` | The bridge (`kja-bridge-k2.dll`) loaded into each campaign: real-time combat, first person, space combat, the console and the other gameplay systems. See `bridge/BUILD.md`. | MSVC 14.44, x86 |
| `openjk/` | The modified OpenJK (Jedi Academy) runtime: engine and game library (GPL version 2 only). See `openjk/BUILD.md`. The renderer is in `openjk/renderer/`; the space combat runtime is under the written offer in `openjk/SOURCE_OFFER.md`. | MSVC, x64 |
| `scripts/` | Kotor Academy's own game scripts (NWScript), shipped as `.ncs` in the campaign `Override` folders. Since v0.2.20: the KOTOR I dueling ring fix. See `scripts/README.md`. | Any KOTOR NWScript compiler |

The same OpenJK source also comes as `KJA_OpenJK_source_*.zip` with each release.

This folder matches v0.2.9: the bridge builds `kja-bridge-k2.dll` eaf499a8… (KOTOR II) and fad08346… (KOTOR I); OpenJK builds the two `jagamex86_64.dll` that v0.2.9 ships, 69ffd284… (KOTOR II campaign) and e2e9eab7… (KOTOR I campaign); details in `bridge/BUILD.md` and `openjk/BUILD.md`.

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
The spec builds the current Setup (v36, `kja_setup_app_v029e.py` with `kja_direct_setup_v020b.py`, `kja_direct_update_v010q.py` and `kja_direct_setup_v015q.py`; v36 = v35 + files compressed while they are installed on an NTFS drive and the movies stored once, Setup's own record written before the launch check (also in the launcher's update helper), a refusal to install while KOTOR II Steam Workshop items are subscribed, and a Full / Lite preset (Lite leaves out the HD cutscenes); v35 = v34 + repairing an install whose launcher update was stopped during its launch check, with that update's own file list; v34 = v33 with the v0.2.12 built-in mods list, Install / Repair, Finish and Verify on an updated install using that install's own file list (and repairing an install whose two records disagree after a stopped finish step), and the launcher's Setup copy kept current). The built-in mods catalog (`builtin_provenance_v001.json`) is made per release and is not in this repository; see the comment in the spec.
Setup also needs `7z.exe` / `7z.dll` (7-Zip, LGPL) and `innoextract.exe` (zlib licence) next to it. They come in `KJA-tools.zip` on each release, with their licences.

**Backend**
```
cd backend
pyinstaller KotorAcademy.spec
```

## Updates and signatures

Updates are signed. The launcher and the backend only apply an update whose signature matches the release key's public half, which is built into them. The private key is not part of this repository.
