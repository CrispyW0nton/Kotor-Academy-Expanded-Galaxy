# Kotor Academy: Expanded Galaxy - Jedi Academy (OpenJK) source for beta v0.2.11

This package is the corresponding source code, licensed under the GNU General Public License version 2 (the OpenJK licence), for the
Jedi Academy binaries shipped with Kotor Academy: Expanded Galaxy beta v0.2.11 (the engine programs are unchanged since v0.2.0). They are based on OpenJK
(https://github.com/JACoders/OpenJK), commit `260c59c2907187af555a676fe0cc798893bf7757`, with the Kotor Academy changes in
`code/kja` and in the OpenJK files they touch.

| Shipped file | Built from | SHA256 of the shipped file |
|---|---|---|
| `ja/base/jagamex86_64.dll` (KOTOR II side) | `jagame/k2` | `bb55ca4f3b227bd6199a6fe501cd5eae58701fe9ed58a1d451e0ec4f2509157a` (v0.2.11; v0.2.9 - v0.2.10: `69ffd284...`) |
| `ja_k1/base/jagamex86_64.dll` (KOTOR I side) | `jagame/k1` + `tools/postlink_k1.py` | `2f6ce608c4dac3c2ebcf5df42c8468d7144559c9c5033d9c3d1511fe3a26ebd5` (v0.2.11; v0.2.9 - v0.2.10: `e2e9eab7...`) |
| `ja_dist/openjk_sp.x86_64.exe` (KOTOR II side) | `engine/k2` | `2706b0abc46b7dd7bf0fdce7248142a2aba0b57e98d31feba49589f01e978344` |
| `ja_k1/bin/openjk_sp.x86_64.exe` (KOTOR I side) | `engine/k1` | `ff4f188ffc7034778a6fe9f484e063a8164facea212b78551a2b85961ad65afb` |

v0.2.2 adds `code/kja/kja_overlay_guard64_v001.h` (included by `kja_combat_impl_CB01_v001.cpp`): when the game library loads it
declines Discord in-game overlay DLLs in the Jedi Academy process (they crashed the game at start).

v0.2.5 changes four translation units in each game library (`g_missile.cpp`, `kja_combat_impl_CB01_v001.cpp`, `kja_game.cpp`, `kja_npc_ENEMY01_v002_STEALTH01_v005.cpp`); each one is a new `unit_set` folder with exactly the files it was compiled from. All other objects are the same as in the v0.2.2 package. `tools/build.py` now passes the forced include (`/FI`) as an absolute path: the compiler looks for a relative forced include next to the source file, so the v0.2.2 script could not find it. The linker writes the current time into each image (PE header `TimeDateStamp` and its copy in the debug directory); `<game>_link.json` records the shipped value under `link_timestamp`, and with it written back the v0.2.5 link of the shipped objects is byte-identical to the shipped library (KOTOR I after `tools/postlink_k1.py`).

v0.2.6 changes one translation unit in each game library (`kja_follow_FOLLOW02_v001.cpp`, companion follow: companions step aside for the player in doorways and after turns); it is a new `unit_set` folder with exactly the files it was compiled from. All other objects are the same as in the v0.2.5 package. With the shipped `link_timestamp` written back, the v0.2.6 link of the shipped objects is byte-identical to the shipped library (KOTOR I after `tools/postlink_k1.py`).

v0.2.11 changes one translation unit in each game library (v0.2.10 shipped the v0.2.9 libraries): `bg_pmove.cpp` (JKA mode: standing still on flat ground no longer bends the legs as if on a slope). It is a new `unit_set` folder with exactly the files it was compiled from; the old folder that held only this unit was dropped. All other objects are the same as in the v0.2.9 package. With the shipped `link_timestamp` written back, the v0.2.11 link of the shipped objects is byte-identical to the shipped library (KOTOR I after `tools/postlink_k1.py`).

v0.2.9 changes two translation units in each game library (v0.2.7 and v0.2.8 shipped the v0.2.6 libraries): `g_weapon.cpp` (point-blank blaster shots: a bolt fired at a target in contact no longer spawns past it) and `kja_game.cpp` (close-range blaster aim: shots at a target up close follow the aimed line instead of the camera pitch). Each is a new `unit_set` folder with exactly the files it was compiled from. All other objects are the same as in the v0.2.6 package. With the shipped `link_timestamp` written back, the v0.2.9 link of the shipped objects is byte-identical to the shipped library (KOTOR I after `tools/postlink_k1.py`).

Other OpenJK-based files of the same release (the renderer, the space combat runtime and two unused folders) are covered by the
written offer in `SOURCE_OFFER.md`.

## Layout

- `<part>/<game>/` - the exact source files compiled into that binary (each translation unit's own tree, as it was built).
- `<part>/<game>_commands.json` - one entry per object: source file, compiler options (all paths relative to `<part>/`), object name
  and the SHA256 of the object that was linked into the shipped file.
- `<part>/<game>_link.json` - link order, linker options, the output name, upstream link inputs (engine only) and the shipped SHA256.
- `jagame/link/k1/imports350.asm` - KOTOR I side only: the import table stub, assembled with `ml64` and linked first.
- `tools/build.py` - compiles and links one binary; `tools/postlink_k1.py` - the KOTOR I post-link step.

## Toolchain

Windows 10/11 x64, Visual Studio 2022 with MSVC 14.44 (14.44.35207) and Windows SDK 10.0.26100.0. Open a command prompt and run
`vcvarsall.bat x64 10.0.26100.0 -vcvars_ver=14.44`, then Python 3.10 or newer from the package root.

## Build

```
python tools/build.py jagame k2
python tools/build.py jagame k1
python tools/postlink_k1.py jagame/out/k1/jagamex86_64.dll
python tools/build.py engine k2
python tools/build.py engine k1
```

The KOTOR I game library needs one post-link step: two model paths, `models/players/reborn/model.glm` and
`models/players/reborn/model_kjfd_spirit.skin`, are changed to the `ajunta` player model (same length, 12 bytes). That is the only
difference between the link output and the shipped file.

The engine link also uses unmodified OpenJK inputs, listed per game in `engine/<game>_link.json` (`upstream_inputs`). Copy them into
`engine/upstream/` before linking the engine: `SDL2main.lib` and `SDL2.lib` (OpenJK `lib/SDL2/lib/x64`), `minizip.lib` and `zlib.lib`
(the OpenJK CMake targets `minizip` and `zlib`), `winquake.res` (OpenJK's Windows resource script compiled with `rc`), and
`win_manifest.manifest` (OpenJK `shared/sys`).

## Reproducibility

Every object was recompiled from this package with the toolchain above and compared with the object that was linked into the shipped
file: per binary, all but 10 objects are byte-identical, and those 10 have identical code sections (they differ only in
non-code sections such as build-time data). The KOTOR I post-link step reproduces the shipped KOTOR I library exactly from its link output.

## Licence and credits

OpenJK and these changes: GNU General Public License version 2 (see the OpenJK licence in the OpenJK tree and `LICENSE` in the Kotor
Academy repository). Parts of the KOTOR-side tooling credit other authors under their own licences; see `CREDITS.md` in the repository.
Star Wars, Jedi Academy and Knights of the Old Republic are trademarks of their owners; no game data is included here.
