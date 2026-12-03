# Source code

Kotor Academy's own programs. They are licensed under GPL-2.0-or-later with the exception in [LICENSE-EXCEPTION.md](../LICENSE-EXCEPTION.md); see [LICENSE](../LICENSE).
Artwork, audio and game-derived files are not covered (see the main README).

| Folder | What it is | Built with |
|---|---|---|
| `launcher/` | The Kotor Academy launcher: Play, Configure, Check for Updates, Verify, bug reports. Launcher design, artwork and original audio by Thor110, adapted at his request. | .NET 9 SDK (Windows) |
| `setup/` | `KJA-Setup.exe`: installs Kotor Academy from your own games, the mod archives you downloaded, and our content pack. Every file is checked against its SHA-256. | Python 3.14 + PyInstaller 6.19 |
| `backend/` | The installed backend (`KotorAcademy.exe`): starts a session, applies signed updates (delta-update), verifies files. | Python 3.14 + PyInstaller 6.19 |

The Jedi Academy runtime (modified OpenJK) is published separately: see `KJA_OpenJK_source_*.zip` on the releases page.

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
Setup also needs `7z.exe` / `7z.dll` (7-Zip, LGPL) and `innoextract.exe` (zlib licence) next to it. They come in `KJA-tools.zip` on each release, with their licences.

**Backend**
```
cd backend
pyinstaller KotorAcademy.spec
```

## Updates and signatures

Updates are signed. The launcher and the backend only apply an update whose signature matches the release key's public half, which is built into them. The private key is not part of this repository.
