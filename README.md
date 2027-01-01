# Kotor Academy: Expanded Galaxy

**Play Knights of the Old Republic I and II with Jedi Academy's real-time combat.** The story, companions, choices and dice rolls
stay. The fights become live: lightsaber duels with real exchanges, acrobatics, Force powers you control yourself, first-person
blasters and a rebuilt character creator. The original KOTOR combat is still there whenever you want it.

**[Download for Steam](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/installer-v0.2.80)** ·
**[Download for GOG](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/beta-v0.2.99)** ·
**[Help on Discord](https://discord.gg/zyU7su59Hd)** ·
[What's new](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases)

The mod is free and in beta. New versions come out often and install themselves.

## Install in four steps

### 1. Get these ready

| You need | Good to know |
|---|---|
| **KOTOR I, KOTOR II and Jedi Knight: Jedi Academy** | From Steam or GOG, in English, without mods. Start each game once. |
| **Star Wars: The Old Republic** | Free to play. It only has to be installed. |
| **[.NET 9 Desktop Runtime (x64)](https://dotnet.microsoft.com/download/dotnet/9.0)** | A small Microsoft download. Newer versions don't replace it. |
| **Free space on an NTFS drive** | About **76 GB** when finished. While installing, about 83 GB, plus about 51 GB for the downloads (29 GB without the HD cutscenes). Setup checks this for you. |

**On Steam, one more thing:** unsubscribe from all KOTOR II Workshop mods. Setup has a button that takes you there.

Did you mod your games before? Use **Verify integrity of game files** in Steam or **Verify / Repair** in GOG Galaxy first.
Your own games are only read, never changed.

### 2. Download Setup

Make a new folder such as `C:\KJA_Setup` and save `KJA-Setup.exe` there. Please don't use Downloads, Desktop or OneDrive.

- **Steam:** take it from the [installer page](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/installer-v0.2.80).
- **GOG:** take it from the [v0.2.99 page](https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/releases/tag/beta-v0.2.99), which also has the GOG guide.

### 3. Press "Download and install"

1. Start `KJA-Setup.exe`. It finds your games by itself.
2. Choose a short, empty folder for the mod, for example `D:\KotorAcademy`.
3. Choose **Full**, or **Lite** if you want to save space (Lite leaves out the HD cutscenes).
4. Press **Download and install**.

Most mod files download by themselves. For 23 files the websites want a real person to click, so Setup opens a window for them: sign in
to Nexus Mods (a free account is enough) and press **Slow download** for each one.

Stopped halfway? Start Setup again. It carries on where it was.

### 4. Play

When Setup says **READY TO PLAY**, open the **Kotor Academy** shortcut.

The first time, the launcher brings you up to date by itself. There are many updates, so give it some time. If it says that another
update is available, close it and open it again. When **Check for Updates** says "No newer update on this channel", press **Play**.

**Want 37 GB back?** Once Setup has said **READY TO PLAY**, you can delete `KJA_PACK_S001.zip` to `KJA_PACK_S011.zip` and
`k2rs_30fps_1920x1080.7z` from the folder with your downloads. If you ever install or repair again, press **Download and install**: Setup then loads them again (37 GB). Keep the other
archives: some of them need a click on a website.

## Updates

Close the game, then start the launcher. That's all. Your saves, options and keys stay as they are.

## Something not working?

- **Quick answers:** [Install help](docs/INSTALL_HELP.md) covers changed game files, missing files, antivirus programs, drive space and repair.
- **Ask us:** join the [Discord](https://discord.gg/zyU7su59Hd) and send `KJA_SETUP_LOG.txt` from your install folder.
- **Found a bug in the game?** Press **F6** and choose **Report bug**. You see what is sent first, and you need no account.

## Adding your own mods

Open the launcher and choose **Mods**. Add a .zip, .7z or .rar, switch mods on and off, and change their order. Kotor Academy keeps a copy
of every file a mod changes and puts it back when you remove the mod. More in [Install help](docs/INSTALL_HELP.md#adding-your-own-mods).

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

