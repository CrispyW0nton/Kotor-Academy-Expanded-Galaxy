# Kotor Academy: Expanded Galaxy

**Knights of the Old Republic I and II with Jedi Academy's real-time combat.** Kotor Academy: Expanded Galaxy keeps the story,
choices, companions, world and dice rolls of both games, and runs the fight on a hidden Jedi Academy runtime: lightsaber duels
with real exchanges, acrobatics, Force powers you control, first-person blasters and a rebuilt character creator.

> Status: beta (v0.2.100). Updates arrive through **Check for Updates** in the launcher. Join the [Discord](https://discord.gg/zyU7su59Hd).

## How to install

**1. Before you start**
- From Steam or GOG, install these games and start each one once. Use the English version, with no beta branch:
  - *Knights of the Old Republic*
  - *Knights of the Old Republic II - The Sith Lords*
  - *Jedi Knight: Jedi Academy* (from Steam or GOG)
- Steam only: unsubscribe from every Workshop mod for *Knights of the Old Republic II*. Setup (v36 and newer) checks this and does not
  install while any are still there: press **Open my subscriptions**, unsubscribe, start Steam once so it removes them, then press **Check again**.
- Setup copies files from your own games, so they must be unmodified. If you installed mods with KOTORModSync, Setup (v29 and
  later) takes the original files from KOTORModSync's own backup of the game by itself. If other mods changed the game folders, first
  use Steam's **Verify integrity of game files** on each game (Properties > Installed Files), or in GOG Galaxy **Manage installation** > **Verify / Repair**. Setup tells you which game it is if it
  finds changed files. An install folder made with an older Setup: download the current `KJA-Setup.exe` and press **Install / Repair**.
- GOG: KOTOR I and KOTOR II from GOG are supported since v0.2.99. The [v0.2.99 page](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/beta-v0.2.99) has the guide
  for GOG and says how much room you need. Download `KJA-Setup.exe` from that page, not from the Installer release, and choose a new, empty install folder.
- Install *Star Wars: The Old Republic* (free to play). Setup needs it.
- Install the [Microsoft .NET 9 Desktop Runtime (x64)](https://dotnet.microsoft.com/download/dotnet/9.0).
- Free space with Setup v36 and newer on a normal Windows (NTFS) drive: about **83 GB** at the peak while installing and about **76 GB**
  when finished (measured on a clean install; Setup compresses the files while they install), plus about **51 GB** for the downloads
  (about **29 GB** without the upscaled cutscenes). Setup checks the drive and says how much it needs, with some room to spare.
  Older Setup versions needed about **185 GB** while installing; the launcher then shrinks the install to about **76 GB** in the background.
  Leave the launcher open until the line at the bottom says **Storage optimized**. From launcher v0.2.13, if you press Play first, the
  clean-up carries on where it stopped the next time you open the launcher.
  On a drive formatted **exFAT** or FAT32 (many external USB drives) it needs far more: every file takes whole storage blocks, and with
  1 MB blocks the install's 169,000 files measured about **380 GB at the peak** with the downloads, about **335 GB** when finished, and the
  launcher cannot shrink it there. Setup (v33 and newer) checks the drive's block size and says how much room it needs. An NTFS drive is best.

**2. Install**
- Download **`KJA-Setup.exe`** (38.3 MB) from the [Installer release](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/installer-v0.2.80) into an empty folder of its own outside Downloads, Desktop and OneDrive. Steam: use this Setup, not the `KJA-Setup.exe` attached to a game release (beta-v0.2.x). GOG: use the `KJA-Setup.exe` from the [v0.2.99 page](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/beta-v0.2.99). A folder such as `C:\KJA_Setup` works; run it there. Setup keeps itself current: each time it starts, it checks the release and replaces itself with a newer Setup if there is one. A Setup downloaded before December 4, 2026 (v024 or older) cannot do this: download it once more. This installer installs v0.2.80; the launcher then updates it to the current release (v0.2.81) in one step (see **3. Updates**).
- Check the folders it found. Set **Install Kotor Academy to** to a short path without spaces, for example `D:\KotorAcademy`.
  If an install stopped part-way, just run Setup again: it opens the same install folder and places only the files still missing.
- **Install: Full / Lite** (Setup v36 and newer): **Lite** leaves out the HD cutscenes (it unticks **Upscaled cutscenes**); **Full** ticks it again.
- **Upscaled cutscenes** is ticked: Setup downloads the 1080p HD cutscenes (about 22 GB more). Untick it to keep the game's original
  cutscenes. If that one download does not finish, Setup installs with the original cutscenes; to add the upscaled ones later, put
  `k2rs_30fps_1920x1080.7z` in the **Downloaded mod archives** folder, start KJA-Setup.exe (it updates itself to v34 or newer) and press
  **Install / Repair**.
- **KOTOR I mods...** lists the KOTOR I community mods. Untick the ones you don't want; a mod that needs another one goes off with it.
  They are not installed automatically yet; your choice is kept with the install for when they are.
- Press **Download and install**. Setup downloads the Kotor Academy files and every mod archive from its author's own page and checks
  each file. Most of the 192 mod archives download by themselves (Deadly Stream, Mega, GitHub, Dropbox and the files on our release).
  23 still need your click, because those sites need a person to start the download: a download window opens as soon as the
  first one is due, while the other downloads carry on. Sign in to Nexus Mods there (a free account is fine) and press **Slow download**
  for each Nexus file (22 files); the last one, on GameFront, needs one click. Interrupted? Run Setup again; it continues. **Install / Repair** uses only the files already next to Setup: if one is from an earlier release, Setup says so; press **Download and install** to replace it.
- When Setup says **READY TO PLAY**, start the game with the **Kotor Academy** shortcut.
- If Setup cannot make the shortcut, Setup v37 and newer say so and finish anyway. Start the game with
  `game\.kja\runtime\launcher\KotorAcademyExpandedGalaxy.exe` in your install folder (double-click it). Setup v36 could
  stay on "Working..." at that step: close it and start KJA-Setup.exe again, and it updates itself to the current Setup.

**3. Updates**
- In the launcher, press **Check for Updates**. Updates install the next time you press **Play**.
- After a new install the launcher installs one update each time you open it (a Setup window shows it). Close the launcher and open
  it again until **Check for Updates** says "No newer update on this channel"; then you have the current release. Then leave the
  launcher open, without pressing **Play**, until the bottom line says **Storage optimized** (NTFS drives; about an hour).
- Setup's **Install / Repair** on an updated install: Setup v34 and newer repair it with that install's own file list, so no older
  files are put back. An older Setup does not: start KJA-Setup.exe so it updates itself before you press Install / Repair.

Need help? Join our [Discord](https://discord.gg/zyU7su59Hd) and send `KJA_SETUP_LOG.txt` from your install folder.

## Adding your own mods
- Open the launcher and choose **Mods**. Add a mod archive (.zip, .7z or .rar), switch mods on and off, and change their order. Each mod
  shows its size and the free space on your drive.
- Kotor Academy keeps a copy of every file a mod changes and puts it back when you remove the mod, so your install stays as it was.
- TSLPatcher / HoloPatcher mods are applied with PyKotor's patcher. Mods that change the same tables or dialogue as Kotor Academy are
  combined with ours automatically; a real clash (the same entry changed two ways) is held, and the exact entries are shown.
- A mod that would overwrite one of Kotor Academy's own tables or scripts with a loose file is held, and the reason is shown. Use the
  mod's TSLPatcher version if it has one.
- Files in your game folders that Kotor Academy did not install (left from earlier mods) are listed: move them aside (kept, with a list
  of what moved) or keep them as a mod.
- Updates take your mods off first and put them back afterwards.
- **Built-in mods** tab: switch off (and back on) the mods Kotor Academy ships that can be removed safely. The others are greyed out,
  with the reason (for example, built into Kotor Academy's combined tables).
- The Mods page uses a copy of KJA-Setup kept in your install folder, with 7-Zip. You do not need to install 7-Zip yourself.
  Setup (v34 and newer) keeps that copy current: start KJA-Setup.exe once (it updates itself) and it refreshes the copy.
- If the **Built-in mods** tab says "Verified built-in provenance is unavailable for this release", start KJA-Setup.exe once and wait
  until it says it is the current Setup (v34 or newer). That refreshes the copy the launcher uses. Nothing is installed again.

### Why about 185 GB
The install is two complete campaign folders (KOTOR II, and KOTOR I on the KOTOR II engine), each with the HD textures and HD movies, plus models including the character creator heads: 152.5 GB right after Setup, which wants 30 GB of working room on top while it installs. Your own games are only read. The first time the launcher opens, it cleans up in the background: it shares the identical movies between the two campaigns and uses Windows file compression. Measured on a clean install: 152.5 GB after Setup, **75.6 GB** after the clean-up. Explorer's folder size can show more, because it counts the shared movies twice. Setup v36 and newer do this while they install (NTFS drives), so the install needs far less free space; measured figures will follow.

## Known issues
- **Launch check: `game/BasiliskLauncher.exe` missing** (Play refused), or Setup reports that `Basilisk_War_Droid_1.0.3.zip` has the wrong size.
  - Cause seen so far: a security program removed or changed the file after Setup placed it. Reported with Kaspersky, which also changed the zip.
  - What the file is: `BasiliskLauncher.exe` is the Basilisk War Droid mod's own launcher, unmodified from the author's release. Setup checks it byte for byte (SHA-256). The launcher starts both games through it.
  - Steps: look in your security program's quarantine or protection history. If you choose to allow the file, make sure the zip in your download folder is the author's original again (download it again if it was changed). Then start KJA-Setup.exe (it updates itself to v34 or newer) and press **Install / Repair**, not only the finish step: Repair puts back the missing file and runs the launch check again. On an updated install, Setup v34 and newer repair with that install's own file list, so no older files are put back.
- **Launcher update refused: "This update is for a different installed build."**
  - Cause: Setup, or a launcher update, was stopped during its launch check (its last step, a few minutes: closing Setup, shutting down or restarting the PC), so the install's two records name different releases.
  - Steps: start KJA-Setup.exe, press **Install / Repair** and leave the window open until it says **READY TO PLAY**. Then open the launcher: it installs the updates again, one each time you open it (see How to install).
- Discord's in-game overlay used to close the game at start with a "Runtime Error" box; since v0.2.2 the game guards against it. If you still see that box, turn the overlay off for Kotor Academy (Discord: User Settings > Game Overlay) and tell us on Discord.

## Reporting a bug
In the game, open the console (**F6**) and choose **Report bug**. It shows you what the report contains before anything is sent, and needs
no account. If you are offline, the report is kept and you can send it later. You can also use **Bug Report** in the launcher,
which opens a prefilled issue here (that needs a GitHub account).

## Updating
Press **Check for Updates** in the launcher. The update downloads in the background and is applied the next time you press
**Play**. Your saves, options and key bindings are kept.

## Basilisk War Droid
[Basilisk War Droid 1.0.3](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/download/installer-v0.2.80/Basilisk_War_Droid_1.0.3.zip) is ShaolinGhost's own KOTOR II mod, which Kotor Academy uses.
The source code of its installer and its other programs is in [basilisk-war-droid](basilisk-war-droid).

## Credits and licences
Kotor Academy builds on the work of many others. See [CREDITS.md](CREDITS.md) and the licence texts in [licenses](licenses).

- Our own source code is free software under the **GNU General Public License, version 2 or (at your option) any later
  version** ([LICENSE](LICENSE), `GPL-2.0-or-later`), with the permission in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md).
- The Jedi Academy runtime is a modified [OpenJK](https://github.com/JACoders/OpenJK) (GPL version 2 only, based on commit
  260c59c2907187af555a676fe0cc798893bf7757). Its source and build files are in [src/openjk](src/openjk) and come with the releases that change them (`KJA_OpenJK_source_v0.2.6.zip` on v0.2.6, `KJA_OpenJK_source_v0.2.9.zip` on v0.2.9, `KJA_OpenJK_source_v0.2.25.zip` on v0.2.25). The renderer is in
  `src/openjk/renderer`; the space combat runtime is under the written offer in `src/openjk/SOURCE_OFFER.md`.
- Parts by others keep their own licences and notices.
- Artwork, audio, models, maps and anything made from the games or from other mods are **not** covered by the GPL. They belong
  to their authors and may not be reused without their permission.

## Other modders' work, install order and conflicts
- Every mod in the build is credited with its author in CREDITS.md, and players download the mods from their authors' own pages (PLAYER_DOWNLOADS_v0.2.25.csv). Authors who asked to be linked without their name are linked only.
- We asked the authors on DeadlyStream for permission.
- Install order and conflicts: the build follows the community mod builds' install order; conflicts across about 166,000 files were resolved with ModSync and JC's KOTORganizer. KOTOR I is played on the KOTOR II engine, so KOTOR I mods are ported: models and textures directly, scripts and other files with Ghost Studio.
- Authors: if you want your work handled differently, open an [issue](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/issues) or contact us on [Discord](https://discord.gg/zyU7su59Hd) and we will act on it.
- DeadlyStream: https://deadlystream.com/topic/12589-kotor-academy-expanded-galaxy-beta-v024-kotor-i-and-ii-in-one-game-with-jedi-academy-combat/

- The downloader (kja-dl, inside `KJA-Setup.exe`) is a separate GPL-3.0-or-later program; parts of it are adapted from Wabbajack.

## Voice & Audio Transparency Note

This mod features custom dialogue performed by the mod creator and processed using a voice-conversion (speech-to-speech) filter to approximate the character’s original tone.

**Human Performance**  
Every line was written, acted, and spoken into a microphone by the developer. No text-to-speech generation was used.

**Non-Commercial Fan Project**  
This mod is 100% free, non-commercial, and created solely out of appreciation for the original game and characters.

**No Affiliation**  
The original voice actor had no involvement in, endorsement of, or connection to this project.

**Takedown Policy**  
Out of respect for the original performers and rights holders, any audio files will be promptly removed upon direct request from the voice actor, their representatives, or the studio.

## Legal
A fan project. The games are required and are not included. Not affiliated with or endorsed by Lucasfilm, Disney, LucasArts,
BioWare, Obsidian Entertainment, Raven Software, Electronic Arts or Aspyr.

Created by Kaigen Interactive.
