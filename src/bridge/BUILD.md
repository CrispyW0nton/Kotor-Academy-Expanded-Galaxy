# Kotor Academy: Expanded Galaxy - bridge source (kja-bridge-k2.dll)

The bridge is Kotor Academy's own code (GPL-2.0-or-later with the exception in `LICENSE-EXCEPTION.md`). It is loaded into the KOTOR II
engine (`swkotor2.exe`, 32-bit) of each campaign and connects it to the Jedi Academy runtime: real-time combat, the launcher hand-off,
first person, space combat, the in-game console and the rest of the gameplay systems.

| Shipped file | Built from | SHA256 of the shipped file (v0.2.10) |
|---|---|---|
| `game/patches/kja-bridge-k2.dll` (KOTOR II campaign) | `k2/` | `9ab4cfa9e52e2b4821a0acd13ef0cc47e14f89633aca6ebb699adc49794e28a0` |
| `k1game/patches/kja-bridge-k2.dll` (KOTOR I campaign) | `k1/` | `6e50c33197ef72d309eb9c08021c1e88cdff65c2d5f1f457f2514b0b57753862` |

## Layout

- `<game>/bridge/` - the main unit (`native/bridge_root_registration_JR01_v001.cpp`) and every header it includes.
- `<game>/console/` - the console unit (`native/s1_transaction_console_JR01_v001.cpp`) and its headers.
- `<game>/exports.def` - the bridge's exports; `k1/imports.asm` - KOTOR I only: the import table stub, assembled with `ml`.
- `<game>_build.json` - compile options per unit (relative paths), link options and order, the shipped SHA256.
- `build_bridge.py` - compiles, assembles and links one campaign's bridge.

## Build

Windows, Visual Studio 2022 with MSVC 14.44 and Windows SDK 10.0.26100.0, 32-bit (x86) environment:

```
vcvarsall.bat x86 10.0.26100.0 -vcvars_ver=14.44
python build_bridge.py k2
python build_bridge.py k1
```

## Reproducibility

Every object was recompiled from this folder with the toolchain above and compared with the object linked into the shipped library: the
machine code is identical (the order of functions inside an object depends on the source folder's path, so the bytes of the object file
differ only in that order). Comments that referred to private notes were shortened; no code was changed.

## Notes

The bridge calls functions inside `swkotor2.exe` by address; it contains no game code and no game data. It needs your own copies of the
games, installed through Kotor Academy's Setup.

Note: the shipped bridges (v0.2.7 and newer) were also compiled with `/d1trimfile:<tree root>\` so that embedded source file names are tree-relative (for example `BRIDGE\base\k2\v004\...`). It changes no code; it is left out of `<game>_build.json` because it needs an absolute local path.
