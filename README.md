# Kotor Academy: Expanded Galaxy

**Knights of the Old Republic I and II with Jedi Academy's real-time combat.** Kotor Academy: Expanded Galaxy keeps the story,
choices, companions, world and dice rolls of both games, and runs the fight on a hidden Jedi Academy runtime: lightsaber duels
with real exchanges, acrobatics, Force powers you control, first-person blasters and a rebuilt character creator.

> Status: beta (v0.2.0). Updates arrive through **Check for Updates** in the launcher. Join the [Discord](https://discord.gg/zyU7su59Hd).

## How to install

Takes about 1 to 2 hours once everything is downloaded. Your Steam games are only read, never changed.

**1. Before you start**
- From Steam, install these games and start each one once. Use the English version, with no beta branch:
  - *Knights of the Old Republic*
  - *Knights of the Old Republic II - The Sith Lords*
  - *Jedi Knight: Jedi Academy*
- In Steam, unsubscribe from every Workshop mod for *Knights of the Old Republic II*.
- Install *Star Wars: The Old Republic* (free to play). Setup needs it.
- Install the [Microsoft .NET 9 Desktop Runtime (x64)](https://dotnet.microsoft.com/download/dotnet/9.0).
- Free space:
  - about **210 GB** on a normal Windows (NTFS) drive for the game;
  - about **60 GB** more for the downloads, which can be on another drive.

**2. Download**
- Make a folder, for example `D:\KJA_Setup`.
- From the [v0.2.0 release](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/beta-v0.2.0), download **every file** into that folder (about 23 GB). Don't unzip anything.
- Inside that folder, make a folder named `originals`.
- Open `PLAYER_DOWNLOADS_v0.2.0.csv`. Download each mod from the page listed next to it into `originals` (168 archives, about 37 GB):
  - Leave them packed, exactly as downloaded.
  - Skip rows marked "provided with this release". Those are already included.

**3. Install**
- Close KOTOR, Jedi Academy and their launchers. Steam can stay open.
- Run `KJA-Setup.exe` and check the folders it found:
  - **Downloaded mod archives**: your `originals` folder.
  - **Install Kotor Academy to**: a short path without spaces, for example `D:\KotorAcademy`.
- Press **Install / Repair**:
  - If Setup lists missing archives, download those into `originals` and press it again.
  - If the install is interrupted, run Setup again. It continues where it stopped.

**4. Play and update**
- When Setup says **READY TO PLAY**, start the game with the **Kotor Academy** shortcut.
- In the launcher, press **Check for Updates** to get the latest version (v0.2.1). It installs the next time you press **Play**.

Need help? Join our [Discord](https://discord.gg/zyU7su59Hd) and send `KJA_SETUP_LOG.txt` from your install folder.

### Why about 210 GB
the install is 178 GiB - two complete campaign folders (KOTOR II, and KOTOR I on the KOTOR II engine), each with the HD textures (~63 GB) and HD movies (~21 GB), plus models including the character creator heads; Setup wants 30 GB of working room on top while it installs. Your Steam games are only read. About half of it is the same files in both campaigns, and we're working on sharing them, which should roughly halve the size.

## Known issues
- If the game closes at start with a "Runtime Error" box, that is Discord's in-game overlay hooking into the game: turn the overlay off for Kotor Academy (Discord: User Settings > Game Overlay) or press Play again. A fix is coming.

## Reporting a bug
In the game, open the console (**F6**) and choose **Report bug**. It shows you what the report contains before anything is sent, and needs
no account. If you are offline, the report is kept and you can send it later. You can also use **Bug Report** in the launcher,
which opens a prefilled issue here (that needs a GitHub account).

## Updating
Press **Check for Updates** in the launcher. The update downloads in the background and is applied the next time you press
**Play**. Your saves, options and key bindings are kept.

## Credits and licences
Kotor Academy builds on the work of many others. See [CREDITS.md](CREDITS.md) and the licence texts in [licenses](licenses).

- Our own source code ([src](src): the launcher, Setup and the installed backend) is free software under the **GNU General Public License, version 2 or (at your option) any later
  version** ([LICENSE](LICENSE), `GPL-2.0-or-later`), with the permission in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md).
- The Jedi Academy runtime is a modified [OpenJK](https://github.com/JACoders/OpenJK) (GPL version 2 only, based on commit
  260c59c2907187af555a676fe0cc798893bf7757). Its source and build files come with every release (`KJA_OpenJK_source_v0.2.1.zip`); for the renderer and the space
  combat runtime see the written offer `SOURCE_OFFER.md` inside that zip.
- Parts by others keep their own licences and notices.
- Artwork, audio, models, maps and anything made from the games or from other mods are **not** covered by the GPL. They belong
  to their authors and may not be reused without their permission.

## Other modders' work, install order and conflicts
- Every mod in the build is credited with its author in CREDITS.md, and players download the mods from their authors' own pages (PLAYER_DOWNLOADS_v0.2.0.csv). Authors who asked to be linked without their name are linked only.
- We asked the authors on DeadlyStream for permission.
- Install order and conflicts: the build follows the community mod builds' install order; conflicts across about 166,000 files were resolved with ModSync and JC's KOTORganizer. KOTOR I is played on the KOTOR II engine, so KOTOR I mods are ported: models and textures directly, scripts and other files with Ghost Studio.
- Authors: if you want your work handled differently, open an [issue](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/issues) or contact us on [Discord](https://discord.gg/zyU7su59Hd) and we will act on it.
- DeadlyStream: https://deadlystream.com/topic/12589-kotor-academy-expanded-galaxy-beta-v021-kotor-i-and-ii-in-one-game-with-jedi-academy-combat/

## Legal
A fan project. The games are required and are not included. Not affiliated with or endorsed by Lucasfilm, Disney, LucasArts,
BioWare, Obsidian Entertainment, Raven Software, Electronic Arts or Aspyr.

Created by Kaigen Interactive.
