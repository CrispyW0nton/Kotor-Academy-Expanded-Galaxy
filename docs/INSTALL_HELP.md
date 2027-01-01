# Install help

The short way is on the [front page](../README.md#install-in-four-steps). This page is for when something needs more attention.

**In short**

| What you see | What to do |
|---|---|
| Setup says game files were changed | Steam: **Verify integrity of game files**. GOG Galaxy: **Verify / Repair**. Then press **Download and install** again. |
| Setup stopped part-way | Start it again and keep the same folder. It places only what is missing. |
| A file is missing, or Play is refused | Look in your antivirus program's quarantine, then start Setup and press **Install / Repair**. |
| "This update is for a different installed build" | Start Setup, press **Install / Repair** and wait for **READY TO PLAY**. |
| Not enough space | Choose **Lite**, and use an NTFS drive. |
| No shortcut | Start `game\.kja\runtime\launcher\KotorAcademyExpandedGalaxy.exe` in your install folder. |
| Anything else | [Discord](https://discord.gg/zyU7su59Hd), with `KJA_SETUP_LOG.txt` from your install folder. |

## Known issues
- **Launch check: `game/BasiliskLauncher.exe` missing** (Play refused), or Setup reports that `Basilisk_War_Droid_1.0.3.zip` has the wrong size.
  - Cause seen so far: a security program removed or changed the file after Setup placed it. Reported with Kaspersky, which also changed the zip.
  - What the file is: `BasiliskLauncher.exe` is the Basilisk War Droid mod's own launcher, unmodified from the author's release. Setup checks it byte for byte (SHA-256). The launcher starts both games through it.
  - Steps: look in your security program's quarantine or protection history. If you choose to allow the file, make sure the zip in your download folder is the author's original again (download it again if it was changed). Then start KJA-Setup.exe (it updates itself to v34 or newer) and press **Install / Repair**, not only the finish step: Repair puts back the missing file and runs the launch check again. On an updated install, Setup v34 and newer repair with that install's own file list, so no older files are put back.
- **Launcher update refused: "This update is for a different installed build."**
  - Cause: Setup, or a launcher update, was stopped during its launch check (its last step, a few minutes: closing Setup, shutting down or restarting the PC), so the install's two records name different releases.
  - Steps: start KJA-Setup.exe, press **Install / Repair** and leave the window open until it says **READY TO PLAY**. Then open the launcher: it installs the updates again, one each time you open it (see How to install).
- Discord's in-game overlay used to close the game at start with a "Runtime Error" box; since v0.2.2 the game guards against it. If you still see that box, turn the overlay off for Kotor Academy (Discord: User Settings > Game Overlay) and tell us on Discord.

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

## Every detail of the installation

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
- Close the game and the launcher, then start the launcher again. It installs the update by itself.
- After a new install the launcher installs one update each time you open it (a Setup window shows it). Close the launcher and open
  it again until **Check for Updates** says "No newer update on this channel"; then you have the current release. Then leave the
  launcher open, without pressing **Play**, until the bottom line says **Storage optimized** (NTFS drives; about an hour).
- Setup's **Install / Repair** on an updated install: Setup v34 and newer repair it with that install's own file list, so no older
  files are put back. An older Setup does not: start KJA-Setup.exe so it updates itself before you press Install / Repair.

Need help? Join our [Discord](https://discord.gg/zyU7su59Hd) and send `KJA_SETUP_LOG.txt` from your install folder.

## Why it needs this much space
The install is two complete campaign folders (KOTOR II, and KOTOR I on the KOTOR II engine), each with the HD textures and HD movies, plus models including the character creator heads: 152.5 GB right after Setup, which wants 30 GB of working room on top while it installs. Your own games are only read. The first time the launcher opens, it cleans up in the background: it shares the identical movies between the two campaigns and uses Windows file compression. Measured on a clean install: 152.5 GB after Setup, **75.6 GB** after the clean-up. Explorer's folder size can show more, because it counts the shared movies twice. Setup v36 and newer do this while they install (NTFS drives), so the install needs far less free space; measured figures will follow.

## Reporting a bug
In the game, open the console (**F6**) and choose **Report bug**. It shows you what the report contains before anything is sent, and needs
no account. If you are offline, the report is kept and you can send it later. You can also use **Bug Report** in the launcher,
which opens a prefilled issue here (that needs a GitHub account).

