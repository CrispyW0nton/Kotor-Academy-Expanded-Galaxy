# Basilisk War Droid: source code

This folder holds the source code of the installer and every other program in **Basilisk War Droid 1.0.3**, a mod for KOTOR II by ShaolinGhost. The same source also comes with the mod, in its `Source` folder.

| Program in the mod | Source code | What it does |
|---|---|---|
| `Install Basilisk.exe` | [Installer](Installer) | Checks your game folder, backs up every file it's going to replace, and installs the mod. It can also put the old files back. |
| `BasiliskLauncher.exe` | [Launcher](Launcher) | Starts KOTOR II and loads `KotorPatcher.dll` into it. |
| `KotorPatcher.dll` | [Runtime/src/KotorPatcher](Runtime/src/KotorPatcher) | Loads the add-ons listed in `patch_config.toml` into the running game. |
| `patches/*.dll` | [Runtime/Patches](Runtime/Patches) | The add-ons: extra animations, movie sound, the nose guns and projectile speed. |

The mod also includes `sqlite3.dll`, the public domain SQLite library.

## What the installer does to your PC

- It installs only into the game folder you choose, and stops if a path would lead outside of it.
- It copies every file it's going to replace into the `BasiliskInstaller` folder inside your game folder and checks the copy. **Restore pre-install files** puts them back.
- It never changes `swkotor2.exe`, and it stops if it doesn't know your version of that file.
- It doesn't use the internet. The only other program it starts is Windows' own `tasklist`, to see whether the game is running.

## Check that the source matches

`compare_with_exe.py` reads the installer without starting it and compares the code inside with the source in this folder. It needs Python 3.14:

```
py -3.14 Installer/compare_with_exe.py "path/to/Install Basilisk.exe"
```

SHA-256 of the released files:

| File | SHA-256 |
|---|---|
| `Basilisk_War_Droid_1.0.3.zip` | `e4293e8fd9a3bab7b7b296df6498f2c100fd4d7f038b3883e926a6295c458fee` |
| `Install Basilisk.exe` | `00abc5c26fcb34f27b77a450b49156f404dab24f7634490fa07b47c5c8e19456` |
| `BasiliskLauncher.exe` | `0838eea38d3d5c06593105fa667c46f5ce91d267a113efad399ef1c1be8b8c56` |
| `KotorPatcher.dll` | `747b830eaf09ad22a45d4ec2d973319c40c4147fff84e07e7c65436647d0d3b5` |

## Build it yourself

See [BUILD.md](BUILD.md). The exact versions of everything used are in [DEPENDENCIES.txt](DEPENDENCIES.txt).

## Parts by others

- The launcher and `KotorPatcher.dll` are based on [KotOR Patch Manager](https://github.com/LaneDibello/Kotor-Patch-Manager) by Lane Dibello and contributors ([MIT licence](licences/KotorPatchManager-MIT.txt)).
- The installer uses [PyKotor](https://pypi.org/project/pykotor/) ([LGPL-3.0](licences/PyKotor-LGPL-3.0.txt)). Its source, exactly as used, is in `PyKotor-source.zip`.
- `toml.hpp` is [toml++](https://github.com/marzer/tomlplusplus) ([MIT licence](licences/tomlplusplus-MIT.txt)).

The mod's models, textures, sounds and movie aren't part of this folder.
