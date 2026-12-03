# kja-dl (Kotor Academy downloader): licence and third-party notices

kja-dl is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is distributed WITHOUT ANY
WARRANTY; see `LICENSE-GPL-3.0.txt` for the full text. It is a separate program from Kotor Academy Setup and from the game programs;
Setup only starts it and reads its output.

## Wabbajack

Parts of `KJA.Downloader/Nexus.cs` and `KJA.Downloader/BrowserQueueForm.cs` are adapted from Wabbajack
(https://github.com/wabbajack-tools/wabbajack, commit a44228e42720e9a3c59dd97375328f2ac2e004ab), Copyright (C) the Wabbajack
contributors, licensed under the GNU General Public License version 3 ("The Wabbajack Codebase is under the GPLv3 license"):

- `Wabbajack.DTOs/DownloadStates/ManualDownloadUrls.cs`: the per-file page a download is sent to on Nexus Mods.
- `Wabbajack.Networking.NexusApi/NexusApi.cs`, `Endpoints.cs`: the validate and download-link calls of the Nexus Mods API.
- `Wabbajack.Downloaders.Nexus/NexusDownloader.cs`: Premium accounts download through the API, other accounts through the site's page.
- `Wabbajack.App.Avalonia/ViewModels/Installers/Preflight/AutoOpenPlanner.cs`: when the next manual-download page opens.

The code was rewritten for this program (C#, WinForms + WebView2) and changed: December 2, 2026. kja-dl does not use Wabbajack's
Nexus Mods application registration; it identifies itself as KotorAcademySetup.

## Other components

- MegaApiClient 1.10.5 (https://github.com/gpailler/MegaApiClient), MIT License, Copyright (c) Gregoire Pailler.
- Microsoft Edge WebView2 SDK 1.0.4370.26, Copyright (c) Microsoft Corporation, under the Microsoft WebView2 SDK licence terms
  (BSD-style redistribution licence for the loader and .NET wrappers). The WebView2 runtime itself is installed by Windows / Edge.
- .NET 9 runtime libraries, MIT License, Copyright (c) .NET Foundation and Contributors.

## Sites

kja-dl downloads each file from the page its author published it on. Nexus Mods files are downloaded either by the player pressing the
site's own download button, or through the Nexus Mods API with the player's own API key (Premium members only, as Nexus requires).
