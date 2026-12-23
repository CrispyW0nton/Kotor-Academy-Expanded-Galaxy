# kja-dl - the Kotor Academy downloader

kja-dl downloads the mod archives a Kotor Academy install needs from their authors' own pages and checks every file's SHA-256.
KJA-Setup.exe bundles it and runs it as a separate program. Sites that need a click or a sign-in open in kja-dl's own download window;
sign-ins stay on the sites' pages and kja-dl never sees passwords.

This is the source of kja-dl 0.1.16 (kja-dl.exe SHA-256 690042cd5f8fe216825141189cb2f6e484762ee8f70025b798f43ac39c3cac92 as built with the command below; the shipped file is Authenticode-signed, SHA-256 514f6ab1b224236d638904d2a4e61cfb98c47d5f77a86b36acf16ec5eaf5a455), bundled in KJA-Setup.exe from Kotor Academy v0.2.85 (0.1.16: its one Nexus Mods API request sends Application-Name and Application-Version). Earlier versions: the previous commits of this folder.

## Licence
kja-dl is free software under the GNU General Public License, version 3 or (at your option) any later version: see `LICENSE-GPL-3.0.txt`.
Parts of it are adapted from Wabbajack; see `THIRD_PARTY_NOTICES.md` for Wabbajack and the other components and their licences.

## Build
.NET 9 SDK on Windows. From this folder:

    dotnet publish KJA.Downloader.Cli -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:DebugType=none -p:DebugSymbols=false -o ./out -p:IncludeNativeLibrariesForSelfExtract=true -p:DebugType=none -p:DebugSymbols=false -o ./out

The result is a framework-dependent single `kja-dl.exe` for win-x64 (it needs the .NET 9 Desktop Runtime, as Kotor Academy does).
