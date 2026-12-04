# Kotor Academy: Expanded Galaxy

**Knights of the Old Republic I and II with Jedi Academy's real-time combat.** Kotor Academy: Expanded Galaxy keeps the story,
choices, companions, world and dice rolls of both games, and runs the fight on a hidden Jedi Academy runtime: lightsaber duels
with real exchanges, acrobatics, Force powers you control, first-person blasters and a rebuilt character creator.

> Status: beta (v0.2.4). Updates arrive through **Check for Updates** in the launcher. Join the [Discord](https://discord.gg/zyU7su59Hd).

## How to install

**1. Before you start**
- From Steam, install these games and start each one once. Use the English version, with no beta branch:
  - *Knights of the Old Republic*
  - *Knights of the Old Republic II - The Sith Lords*
  - *Jedi Knight: Jedi Academy*
- In Steam, unsubscribe from every Workshop mod for *Knights of the Old Republic II*.
- Install *Star Wars: The Old Republic* (free to play). Setup needs it.
- Install the [Microsoft .NET 9 Desktop Runtime (x64)](https://dotnet.microsoft.com/download/dotnet/9.0).
- Free space: about **185 GB** on a normal Windows (NTFS) drive while installing, plus about **51 GB** for the downloads (about **29 GB** without the upscaled cutscenes).
  The first time you open the launcher it shrinks the install to about **76 GB** in the background (about an hour; you can play meanwhile).

**2. Install**
- Download **`KJA-Setup.exe`** from the [Installer release](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/installer-v0.2.4) into an empty folder, for example `D:\KJA_Setup`, and run it. Setup keeps itself current: each time it starts, it checks the release and replaces itself with a newer Setup if there is one. A Setup downloaded before December 4, 2026 (v024 or older) cannot do this: download it once more.
- Check the folders it found. Set **Install Kotor Academy to** to a short path without spaces, for example `D:\KotorAcademy`.
- **Upscaled cutscenes** is ticked: Setup downloads the 1080p HD cutscenes (about 22 GB more). Untick it to keep the game's original
  cutscenes. If that one download does not finish, Setup installs with the original cutscenes; to add the upscaled ones later, put
  `k2rs_30fps_1920x1080.7z` in the **Downloaded mod archives** folder and press **Install / Repair**.
- Press **Download and install**. Setup downloads the Kotor Academy files and every mod archive from its author's own page and checks
  each file. A download window opens as soon as the first file needs a click, while the other downloads carry on: sign in to Nexus Mods
  there (a free account is fine) and press **Slow download** for each Nexus file (22 files); one more file needs one click. Interrupted? Run Setup again; it continues. **Install / Repair** uses only the files already next to Setup: if one is from an earlier release, Setup says so; press **Download and install** to replace it.
- When Setup says **READY TO PLAY**, start the game with the **Kotor Academy** shortcut.

**3. Updates**
- In the launcher, press **Check for Updates**. Updates install the next time you press **Play**.

Need help? Join our [Discord](https://discord.gg/zyU7su59Hd) and send `KJA_SETUP_LOG.txt` from your install folder.

### Why about 185 GB
The install is two complete campaign folders (KOTOR II, and KOTOR I on the KOTOR II engine), each with the HD textures and HD movies, plus models including the character creator heads: 152.5 GB right after Setup, which wants 30 GB of working room on top while it installs. Your Steam games are only read. The first time the launcher opens, it cleans up in the background: it shares the identical movies between the two campaigns and uses Windows file compression. Measured on a clean install: 152.5 GB after Setup, **75.6 GB** after the clean-up. Explorer's folder size can show more, because it counts the shared movies twice. We are working on a Setup that does this while it installs, so it needs far less free space.

## Known issues
- Discord's in-game overlay used to close the game at start with a "Runtime Error" box; since v0.2.2 the game guards against it. If you still see that box, turn the overlay off for Kotor Academy (Discord: User Settings > Game Overlay) and tell us on Discord.

## Reporting a bug
In the game, open the console (**F6**) and choose **Report bug**. It shows you what the report contains before anything is sent, and needs
no account. If you are offline, the report is kept and you can send it later. You can also use **Bug Report** in the launcher,
which opens a prefilled issue here (that needs a GitHub account).

## Updating
Press **Check for Updates** in the launcher. The update downloads in the background and is applied the next time you press
**Play**. Your saves, options and key bindings are kept.

## Credits and licences
Kotor Academy builds on the work of many others. See [CREDITS.md](CREDITS.md) and the licence texts in [licenses](licenses).

- Our own source code is free software under the **GNU General Public License, version 2 or (at your option) any later
  version** ([LICENSE](LICENSE), `GPL-2.0-or-later`), with the permission in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md).
- The Jedi Academy runtime is a modified [OpenJK](https://github.com/JACoders/OpenJK) (GPL version 2 only, based on commit
  260c59c2907187af555a676fe0cc798893bf7757). Its source and build files are in [src/openjk](src/openjk) and come with every release (`KJA_OpenJK_source_v0.2.2.zip`). The renderer is in
  `src/openjk/renderer`; the space combat runtime is under the written offer in `src/openjk/SOURCE_OFFER.md`.
- Parts by others keep their own licences and notices.
- Artwork, audio, models, maps and anything made from the games or from other mods are **not** covered by the GPL. They belong
  to their authors and may not be reused without their permission.

## Other modders' work, install order and conflicts
- Every mod in the build is credited with its author in CREDITS.md, and players download the mods from their authors' own pages (PLAYER_DOWNLOADS_v0.2.4.csv). Authors who asked to be linked without their name are linked only.
- We asked the authors on DeadlyStream for permission.
- Install order and conflicts: the build follows the community mod builds' install order; conflicts across about 166,000 files were resolved with ModSync and JC's KOTORganizer. KOTOR I is played on the KOTOR II engine, so KOTOR I mods are ported: models and textures directly, scripts and other files with Ghost Studio.
- Authors: if you want your work handled differently, open an [issue](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/issues) or contact us on [Discord](https://discord.gg/zyU7su59Hd) and we will act on it.
- DeadlyStream: https://deadlystream.com/topic/12589-kotor-academy-expanded-galaxy-beta-v024-kotor-i-and-ii-in-one-game-with-jedi-academy-combat/

- The downloader (kja-dl, inside `KJA-Setup.exe`) is a separate GPL-3.0-or-later program; parts of it are adapted from Wabbajack.

## Legal
A fan project. The games are required and are not included. Not affiliated with or endorsed by Lucasfilm, Disney, LucasArts,
BioWare, Obsidian Entertainment, Raven Software, Electronic Arts or Aspyr.

Created by Kaigen Interactive.
