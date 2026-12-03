# Kotor Academy: Expanded Galaxy

**Knights of the Old Republic I and II with Jedi Academy's real-time combat.** Kotor Academy: Expanded Galaxy keeps the story,
choices, companions, world and dice rolls of both games, and runs the fight on a hidden Jedi Academy runtime: lightsaber duels
with real exchanges, acrobatics, Force powers you control, first-person blasters and a rebuilt character creator.

> Status: beta (v0.2.0). Updates arrive through **Check for Updates** in the launcher. Join the [Discord](https://discord.gg/zyU7su59Hd).

## What you need
- Steam copies of **Knights of the Old Republic**, **Knights of the Old Republic II - The Sith Lords** and
  **Jedi Knight: Jedi Academy** (English, default branch, each started once). You must own them; the installer never ships
  the games' files.
- **No Steam Workshop mods** subscribed for Knights of the Old Republic II. Unsubscribe from all of them before installing: the
  Steam version can load subscribed Workshop mods on top of Kotor Academy, and they can break it.
- **Star Wars: The Old Republic** installed (free to play). Setup will not install without it.
- Windows 10/11 (64-bit), Microsoft .NET 9 Desktop Runtime (x64), at least 6 GB of free memory to play.
- About 250 GB of free space on an NTFS drive.
- The mod archives listed in `PLAYER_DOWNLOADS` on the release page. You download them from their authors' pages; Setup reads
  them from the folder you choose and never redistributes them.

## Installing
1. From the Releases page, open **v0.2.0** (the full install set) and download `KJA-Setup.exe` and every other file of that
   release into one folder, then check the SHA256 checksums. Later releases are updates: the launcher installs them for you.
2. Download the listed mod archives into a folder named `originals`.
3. Close the games and run `KJA-Setup.exe`. It finds your games; confirm the folders and choose where to install. Setup only
   reads your game folders and builds a separate Kotor Academy folder. Your own installs, saves and mods are not changed.
4. Start the game with the **Kotor Academy** shortcut.

Run Setup again at any time to continue an interrupted install, to verify, or to repair. Saves and your own settings are kept.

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
  260c59c2907187af555a676fe0cc798893bf7757). Its source and build files come with every release (`KJA_OpenJK_source_v0.2.1.zip`); for the renderer and the space
  combat runtime see the written offer `SOURCE_OFFER.md` inside that zip.
- Parts by others keep their own licences and notices.
- Artwork, audio, models, maps and anything made from the games or from other mods are **not** covered by the GPL. They belong
  to their authors and may not be reused without their permission.

## Legal
A fan project. The games are required and are not included. Not affiliated with or endorsed by Lucasfilm, Disney, LucasArts,
BioWare, Obsidian Entertainment, Raven Software, Electronic Arts or Aspyr.

Created by Kaigen Interactive.
