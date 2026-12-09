# Kotor Academy: Expanded Galaxy - bridge source (kja-bridge-k2.dll)

The bridge is Kotor Academy's own code (GPL-2.0-or-later with the exception in `LICENSE-EXCEPTION.md`). It is loaded into the KOTOR II
engine (`swkotor2.exe`, 32-bit) of each campaign and connects it to the Jedi Academy runtime: real-time combat, the launcher hand-off,
first person, space combat, the in-game console and the rest of the gameplay systems.

| Shipped file | Built from | SHA256 of the shipped file (v0.2.31) |
|---|---|---|
| `game/patches/kja-bridge-k2.dll` (KOTOR II campaign) | `k2/` | `c5e39552fff5182fe7b48f444bd2e65c20d64938d18808e1bc2e3eb397f2c7dc` |
| `k1game/patches/kja-bridge-k2.dll` (KOTOR I campaign) | `k1/` | `1706c9e083a35d207f0fae8c3c8ac5c04a726d052fa9e018c1d9a89d1787a613` |

## Layout

- `<game>/bridge/` - the main unit (`native/bridge_root_registration_JR01_v001.cpp`) and every header it includes.
- `<game>/console/` - the console unit (`native/s1_transaction_console_JR01_v001.cpp`) and its headers.
- `<game>/exports.def` - the bridge's exports; `k1/imports.asm` - KOTOR I only: the import table stub, assembled with `ml`.
- `<game>_build.json` - compile options per unit, link options and object order, the shipped SHA256.
- `build_bridge.py` - compiles, assembles and links one campaign's bridge.

## Build

Windows, Visual Studio 2022 with MSVC 14.44 and Windows SDK 10.0.26100.0, 32-bit (x86) environment:

```
vcvarsall.bat x86 10.0.26100.0 -vcvars_ver=14.44
python build_bridge.py k2
python build_bridge.py k1
```

The script passes sources and include folders to `cl` as absolute paths and adds `/d1trimfile:<game folder>\`. MSVC names
internal (anonymous namespace) symbols after the trimmed source name, and those names decide where functions are placed in the
image. A build with relative paths gives the same code at different addresses. The `bridge/` folder is passed spelled `BRIDGE/`,
the way it was spelled when the shipped files were built; the spelling is part of that name.

## Reproducibility

Both campaigns were rebuilt from this folder with the toolchain above and compared with the shipped v0.2.31 files: `.text`,
`.data` and `.reloc` are identical. `.rdata` differs only in the link timestamp and in the build date and time that
`native/bugreport50_runtime_v001.inl` stores for bug reports (`__DATE__ " " __TIME__`), which every build sets to its own
time. Comments were trimmed and the code was reformatted for publication; no code changed.

## Notes

The bridge calls functions inside `swkotor2.exe` by address; it contains no game code and no game data. It needs your own copies of the
games, installed through Kotor Academy's Setup.
