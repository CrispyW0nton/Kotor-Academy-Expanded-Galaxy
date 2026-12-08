# Kotor Academy: Expanded Galaxy - Jedi Academy (OpenJK) changes

This folder holds only the Kotor Academy side of the Jedi Academy binaries: our own files and the OpenJK files we
changed. Everything else is unmodified OpenJK.

- Upstream: OpenJK (https://github.com/JACoders/OpenJK), commit `260c59c2907187af555a676fe0cc798893bf7757`.
- Licence: GNU General Public License version 2 (GPL-2.0), the OpenJK licence. See `LICENSE` in this repository.
- Complete corresponding source: `KJA_OpenJK_source_v0.2.25.zip`, attached to the v0.2.25 release. It contains every
  file each shipped binary was compiled from, the compiler and linker options per object and the build scripts. Build
  from that package; this folder is for reading and diffing. The renderer and the other OpenJK-based files listed in
  the package's `SOURCE_OFFER.md` are covered by that written offer.

## Layout

| Folder | Binary |
|---|---|
| `jagame/k2/`, `jagame/k1/` | `jagamex86_64.dll`, KOTOR II side and KOTOR I side |
| `engine/k2/`, `engine/k1/` | `openjk_sp.x86_64.exe`, KOTOR II side and KOTOR I side |
| `jagame/link/k1/` | the KOTOR I game library's import stub (assembled with `ml64`) |
| `renderer/main/` | `rdsp-vanilla_x86_64.dll`: the four renderer files we changed |
| `tools/` | `build.py` compiles and links one binary from the package; `postlink_k1.py` is the KOTOR I post-link step |

Under each game folder, `ja/openjk/` mirrors the OpenJK tree: `code/kja/` is ours, the other files there are OpenJK
files with our changes (diff them against the upstream commit above). `protocol/`, `PROTOCOL/` and `switch09/` are
headers shared with the KOTOR-side bridge. `renderer/main/` mirrors the OpenJK tree the same way.

The package builds each object from its own snapshot of the tree (`unit_set_*`), so a few headers exist there in more
than one version. This folder carries the newest one.
