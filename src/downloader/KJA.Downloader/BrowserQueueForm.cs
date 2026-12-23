// The pacing rule of this window (open the next page only once every page already opened has a file arriving, was skipped, or
// failed in a way the player has to look at; a wrong file stops it) is adapted from Wabbajack's AutoOpenPlanner
// (Wabbajack.App.Avalonia/ViewModels/Installers/Preflight/AutoOpenPlanner.cs, https://github.com/wabbajack-tools/wabbajack),
// Copyright (C) the Wabbajack contributors, GNU General Public License version 3. This program as a whole is distributed under the
// GNU General Public License, version 3 or (at your option) any later version; see LICENSE-GPL-3.0.txt and THIRD_PARTY_NOTICES.md.
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace KJA.Downloader;

/// <summary>One window for every archive that needs the player's click: it opens each file's own page (Nexus, Deadly Stream when a
/// guest download was refused, GameFront ...). The player presses the site's Download button, or signs in on the site's own page;
/// the download is caught as it starts and written into the archive folder, and the window moves to the next page while it
/// arrives. Every finished file is checked against the build's checksums of ALL waiting archives, so the order does not matter.
/// Setup never sees passwords: sign-ins happen on the sites' pages and stay in a browser profile of its own
/// (%LOCALAPPDATA%\KotorAcademy\SetupBrowser).</summary>
public sealed class BrowserQueueForm : Form
{
    readonly List<ArchiveItem> waiting; readonly string dir; readonly IProgress<ItemStatus>? progress;
    readonly LiveQueue? live; bool ready;   // 0.4: the caller keeps feeding the window while its automatic downloads run
    readonly WebView2 web = new() { Dock = DockStyle.Fill };
    readonly ListBox list = new() { Dock = DockStyle.Left, Width = 380, IntegralHeight = false, HorizontalScrollbar = true };
    readonly Label help = new() { Dock = DockStyle.Top, Height = 64, Padding = new Padding(10, 8, 10, 4), Font = new Font("Segoe UI", 10f) };
    readonly Button skip = new() { Text = "Skip this one", AutoSize = true }, again = new() { Text = "Open the page again", AutoSize = true },
                    mine = new() { Text = "I downloaded files myself...", AutoSize = true };
    readonly Dictionary<ArchiveItem, string> state = new();
    readonly HashSet<ArchiveItem> arriving = new(), skipped = new();
    readonly HashSet<ArchiveItem> stopped = new();   // 0.1.13: a download of these stopped and could not be resumed
    // 0.1.13: an interrupted download resumes by itself. 0.1.15: 8 tries over about 10 minutes, and the count starts again whenever
    // bytes arrived since the last try, so a slow download that keeps receiving is never given up (player report Dec 20: a throttled
    // 263 MB Nexus file was cut, deleted and sent to the end of the queue, again and again).
    static readonly int[] ResumeWaitSeconds = [5, 15, 30, 60, 60, 120, 120, 180];
    /// <summary>0.1.15: Nexus Slow downloads one at a time - the next Nexus page opens only when the current one has finished.</summary>
    bool NexusBusy => arriving.Any(Nexus.IsNexus);
    DateTime rowsAt;
    string? lastDone;
    DateTime downloadAt;   // 0.1.15: a page that turned into a download is not reported as "did not load"   // 0.1.15: the next page says which file just finished, so a new [waiting] row is not read as the old one
    readonly System.Windows.Forms.Timer closeTimer = new() { Interval = 2500 };
    ArchiveItem? current;
    public IReadOnlyCollection<ArchiveItem> Remaining => live == null ? waiting : waiting.Concat(live.Incoming).Distinct().ToList();
    /// <summary>True when no further archive can join the queue (always, unless the window was opened live).</summary>
    bool Finished => live == null || (live.NoMore && live.Incoming.IsEmpty);
    const string IdlePage = "<html><body style='background:#101216;color:#e6e1d3;font-family:Segoe UI,sans-serif;display:flex;align-items:center;justify-content:center;height:100vh;margin:0'>" +
        "<div style='text-align:center;max-width:640px'><div style='color:#d4af37;font-size:26px;font-weight:bold;margin-bottom:14px'>Nothing needs your click right now</div>" +
        "<div style='font-size:16px;line-height:1.5'>Setup is still downloading other files by itself. Keep this window open: if one of them needs your click, its page opens here. " +
        "The window closes by itself when everything is done.</div></div></body></html>";
    /// <summary>Set when the window could not start (for example the WebView2 runtime is missing).</summary>
    public string? Error { get; private set; }

    // The Kotor Academy look, the same colours as Setup's own window: dark background, gold accents.
    static readonly Color Bg = ColorTranslator.FromHtml("#101216"), PanelBg = ColorTranslator.FromHtml("#1a1d23"), Gold = ColorTranslator.FromHtml("#d4af37"),
                          Ink = ColorTranslator.FromHtml("#e6e1d3"), Dim = ColorTranslator.FromHtml("#8d8a80"), Well = ColorTranslator.FromHtml("#0c0d10"),
                          Btn = ColorTranslator.FromHtml("#2a2e37"), BtnHot = ColorTranslator.FromHtml("#3a3f4b"), Rule = ColorTranslator.FromHtml("#7a1612");

    [System.Runtime.InteropServices.DllImport("dwmapi.dll")]
    static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int value, int size);

    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, sizeof(int)); } catch { }   // dark title bar (Windows 10 2004 and later)
    }

    static void Style(Button b, bool primary = false)
    {
        b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderSize = 0; b.BackColor = primary ? Gold : Btn; b.ForeColor = primary ? Bg : Ink;
        b.FlatAppearance.MouseOverBackColor = primary ? ColorTranslator.FromHtml("#e2c257") : BtnHot; b.FlatAppearance.MouseDownBackColor = primary ? Gold : BtnHot;
        b.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold); b.Padding = new Padding(10, 3, 10, 3); b.Margin = new Padding(3, 2, 6, 2); b.Cursor = Cursors.Hand;
    }

    void DrawRow(object? sender, DrawItemEventArgs e)
    {
        if (e.Index < 0 || e.Index >= list.Items.Count) return;
        var text = list.Items[e.Index]?.ToString() ?? ""; bool sel = (e.State & DrawItemState.Selected) != 0, cur = text.StartsWith('>');
        using (var back = new SolidBrush(sel ? Btn : Well)) e.Graphics.FillRectangle(back, e.Bounds);
        TextRenderer.DrawText(e.Graphics, text, list.Font, e.Bounds, cur ? Gold : text.Contains("[skipped]") ? Dim : Ink, TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix);
    }

    public BrowserQueueForm(IEnumerable<ArchiveItem> items, string dir, IProgress<ItemStatus>? progress = null, LiveQueue? live = null)
    {
        waiting = items.ToList(); this.dir = Path.GetFullPath(dir); this.progress = progress; this.live = live;   // WebView2 needs an absolute download path
        Text = "Kotor Academy Setup - downloads that need your click"; Width = 1440; Height = 920; StartPosition = FormStartPosition.CenterScreen;
        BackColor = Bg; ForeColor = Ink; Font = new Font("Segoe UI", 9.5f);
        try { if (Environment.ProcessPath is { } exe) Icon = Icon.ExtractAssociatedIcon(exe); } catch { }
        web.DefaultBackgroundColor = Bg;
        var head = new Panel { Dock = DockStyle.Top, Height = 54, BackColor = Bg };
        head.Controls.Add(new Label { Text = "Expanded Galaxy  ·  Setup (beta)  ·  downloads that need your click", AutoSize = true, ForeColor = Dim, BackColor = Bg, Font = new Font("Segoe UI", 10.5f), Location = new Point(262, 20) });
        head.Controls.Add(new Label { Text = "KOTOR ACADEMY", AutoSize = true, ForeColor = Gold, BackColor = Bg, Font = new Font("Segoe UI", 18f, FontStyle.Bold), Location = new Point(12, 8) });
        var rule = new Panel { Dock = DockStyle.Top, Height = 2, BackColor = Rule };
        help.BackColor = PanelBg; help.ForeColor = Ink;
        list.BackColor = Well; list.ForeColor = Ink; list.BorderStyle = BorderStyle.None; list.Font = new Font("Segoe UI", 9.5f);
        list.DrawMode = DrawMode.OwnerDrawFixed; list.ItemHeight = 22; list.DrawItem += DrawRow;
        var bar = new FlowLayoutPanel { Dock = DockStyle.Bottom, Height = 46, Padding = new Padding(8, 6, 8, 6), BackColor = Bg };
        Style(again); Style(skip); Style(mine);
        bar.Controls.AddRange([again, skip, mine]);
        Controls.Add(web); Controls.Add(list); Controls.Add(help); Controls.Add(rule); Controls.Add(head); Controls.Add(bar);
        foreach (var a in waiting) state[a] = "waiting";
        list.SelectedIndexChanged += (_, _) => { if (list.SelectedIndex >= 0 && list.SelectedIndex < waiting.Count && waiting[list.SelectedIndex] != current) Show(waiting[list.SelectedIndex]); };
        skip.Click += (_, _) => { if (current != null) skipped.Add(current); Next(current); };
        again.Click += (_, _) => { if (current != null) Show(current); };
        closeTimer.Tick += (_, _) => { closeTimer.Stop(); if (waiting.Count == 0 && Finished) Close(); };
        mine.Click += async (_, _) => await UseOwnFilesAsync();
        Shown += (_, _) => { TopMost = true; BringToFront(); Activate(); TopMost = false; };   // in front of Setup's console, without staying on top
        FormClosing += (_, e) =>
        {
            // closing by itself (all done, or it could not start) never asks; the player closing it early does
            if (e.CloseReason != CloseReason.UserClosing || Error != null || (waiting.Count == 0 && Finished)) return;
            string what = waiting.Count > 0
                ? $"{waiting.Count} file{(waiting.Count == 1 ? "" : "s")} still need{(waiting.Count == 1 ? "s" : "")} your click here, and Setup cannot finish without {(waiting.Count == 1 ? "it" : "them")}.\r\n\r\n" +
                  "Close this window anyway?\r\n\r\n(You can run Setup again later: everything already downloaded is kept.)"
                : "Setup is still downloading other files by itself, and one of them may still need your click here.\r\n\r\nClose this window anyway? It opens again if one does.";
            if (MessageBox.Show(this, what, "Kotor Academy Setup", MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes) e.Cancel = true;
        };
        Load += async (_, _) => await InitAsync();
    }

    async Task InitAsync()
    {
        var profile = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "KotorAcademy", "SetupBrowser");
        try
        {
            var env = await CoreWebView2Environment.CreateAsync(null, profile);
            await web.EnsureCoreWebView2Async(env);
        }
        catch (Exception e)
        {
            Error = e is WebView2RuntimeNotFoundException ? "the Microsoft Edge WebView2 runtime is not installed" : "the download window could not start: " + e.Message;
            MessageBox.Show(this, "The download window could not start (" + Error + ").\r\n\r\nInstall the WebView2 runtime from " +
                            "https://developer.microsoft.com/microsoft-edge/webview2/ and run Setup again, or download the listed files by hand.",
                            "Kotor Academy Setup", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            Close(); return;
        }
        web.CoreWebView2.DownloadStarting += OnDownloadStarting;
        web.CoreWebView2.NewWindowRequested += (_, e) =>
        {
            // keep pop-ups in this window. 0.1.15: on a Nexus page, a pop-up to another site (an advert) is not followed: following it
            // replaced the Nexus page, and its Slow download countdown, with the advert, so the press never became a download.
            e.Handled = true;
            bool follow = current == null || !Nexus.IsNexus(current) || NexusHost(e.Uri) || SameHost(e.Uri, web.CoreWebView2.Source);
            Note($"pop-up {(e.IsUserInitiated ? "after a click" : "by the page")} to {Short(e.Uri)}: {(follow ? "opened here" : "not followed (another site)")}");
            if (follow) web.CoreWebView2.Navigate(e.Uri);
        };
        web.CoreWebView2.NavigationStarting += (_, e) => Note($"page {Short(e.Uri)}{(e.IsUserInitiated ? " (after a click)" : "")}");
        web.CoreWebView2.NavigationCompleted += (_, e) =>
        { if ((!e.IsSuccess || e.HttpStatusCode >= 400) && (DateTime.UtcNow - downloadAt).TotalSeconds > 5
              && e.WebErrorStatus is not (CoreWebView2WebErrorStatus.ConnectionAborted or CoreWebView2WebErrorStatus.OperationCanceled)) Note($"page did not load: {e.WebErrorStatus}, HTTP {e.HttpStatusCode}, {Short(web.CoreWebView2.Source)}"); };
        ready = true;
        if (live != null) while (live.Incoming.TryDequeue(out var a)) if (!waiting.Contains(a)) { waiting.Add(a); state[a] = "waiting"; }
        RefreshList(); Next(null);
    }

    // 0.1.15: the window's own steps go to Setup's log. Addresses lose their query (signed links, sign-in tokens) and are shortened.
    void Note(string what) { var a = current ?? waiting.FirstOrDefault(); if (a != null) progress?.Report(new ItemStatus(a, ItemState.Note, 0, what)); }
    static string Short(string? uri)
    {
        if (!Uri.TryCreate(uri, UriKind.Absolute, out var u)) return "(no address)";
        var s = u.Host + u.AbsolutePath; return s.Length > 120 ? s[..120] + "..." : s;
    }
    static bool NexusHost(string? uri) => Uri.TryCreate(uri, UriKind.Absolute, out var u)
        && (u.Host.EndsWith("nexusmods.com", StringComparison.OrdinalIgnoreCase) || u.Host.EndsWith("nexus-cdn.com", StringComparison.OrdinalIgnoreCase));
    static bool SameHost(string? a, string? b) => Uri.TryCreate(a, UriKind.Absolute, out var x) && Uri.TryCreate(b, UriKind.Absolute, out var y)
        && string.Equals(x.Host, y.Host, StringComparison.OrdinalIgnoreCase);

    /// <summary>Called from any thread when the live queue changed.</summary>
    internal void Pump() { try { if (IsHandleCreated && !IsDisposed) BeginInvoke(Drain); } catch (InvalidOperationException) { } }

    /// <summary>UI thread: takes over what the caller has added since. A new file opens at once when no page is waiting for the
    /// player; otherwise it joins the list. When the caller has said "no more" and nothing waits, the window says so and closes.</summary>
    void Drain()
    {
        if (!ready || live == null) return;
        bool added = false;
        while (live.Incoming.TryDequeue(out var a)) if (!waiting.Contains(a)) { waiting.Add(a); state[a] = "waiting"; added = true; }
        if (added)
        {
            closeTimer.Stop();
            if (current == null) Next(null); else RefreshList();
        }
        else if (waiting.Count == 0) Next(null);
    }

    void RefreshList()
    {
        list.BeginUpdate(); list.Items.Clear();
        int widest = 0;
        foreach (var a in waiting)
        {
            var row = $"{(a == current ? ">" : " ")} [{state[a]}]  {a.FileName}"; list.Items.Add(row);
            widest = Math.Max(widest, TextRenderer.MeasureText(row, list.Font).Width);
        }
        list.HorizontalExtent = widest + 12;   // owner-drawn rows: the list cannot measure them by itself
        list.EndUpdate();
    }

    /// <summary>Opens the next page that still needs the player: first the ones not yet tried, then the skipped ones. Files that
    /// are arriving are left alone. With nothing left to click it says what it is waiting for, or closes when all is done.</summary>
    void Next(ArchiveItem? after)
    {
        if (waiting.Count == 0)
        {
            bool wasIdle = current == null; current = null; RefreshList();
            if (Finished) { help.Text = "All downloads are done. This window closes by itself."; closeTimer.Start(); return; }
            help.Text = "Nothing needs your click right now. Setup is still downloading other files by itself.\r\n" +
                        "Keep this window open: if one of them needs your click, its page opens here. The window closes by itself when everything is done.";
            if (!wasIdle || web.Source == null || web.Source.Scheme != "data") web.CoreWebView2?.NavigateToString(IdlePage);
            return;
        }
        int start = after == null ? 0 : waiting.IndexOf(after) + 1;
        bool nexusBusy = NexusBusy;
        var order = waiting.Skip(start).Concat(waiting.Take(start)).Where(a => !arriving.Contains(a) && !(nexusBusy && Nexus.IsNexus(a))).ToList();
        var pick = order.FirstOrDefault(a => !skipped.Contains(a)) ?? order.FirstOrDefault(a => a != after) ?? order.FirstOrDefault();
        if (pick == null)
        {
            current = null; RefreshList();
            var nx = arriving.FirstOrDefault(Nexus.IsNexus);
            help.Text = nx != null && waiting.Any(a => !arriving.Contains(a))
                ? $"Downloading {nx.FileName} from Nexus ({state.GetValueOrDefault(nx, "downloading")}). Free Nexus downloads go one at a time:\r\n" +
                  "the next Nexus page opens here by itself when this one has finished. Keep this window open."
                : $"Nothing left to click: {arriving.Count} file{(arriving.Count == 1 ? " is" : "s are")} still downloading. This window closes by itself when they are checked.";
            return;
        }
        Show(pick);
    }

    void Show(ArchiveItem a)
    {
        current = a; Describe(a);
        RefreshList();
        web.CoreWebView2?.Navigate(Catalog.BrowserPage(a));
    }

    const string EchoesDownloadName = "KOTOR 2 Echoes of the Republic.zip";

    static string? EchoesDownloadHint(ArchiveItem a) =>
        string.Equals(a.Sha256, "e2ea5023b07d352f3f1559c4b84c3b274dbf49282a2a6233f84b1db41baedb7d", StringComparison.OrdinalIgnoreCase)
            ? "On Deadly Stream, choose .95d under 'See changelog for version', then use that version's Download button. .96d uses the same filename."
            : null;

    void Describe(ArchiveItem a)
    {
        if (EchoesDownloadHint(a) is { } echoesHint)
        {
            help.Text = $"Download: {EchoesDownloadName}  ({a.Bytes:N0} bytes)   -   {waiting.Count} left, {arriving.Count} arriving.\r\n" +
                        echoesHint;
            return;
        }
        string again = !stopped.Contains(a) ? "" : Nexus.IsNexus(a) ? "This one stopped - press Slow download again. "
                                                                      : "This one stopped - press the site's Download button again. ";
        string how = again + (Nexus.IsNexus(a) ? "Press SLOW DOWNLOAD on this page (sign in to Nexus here first if it asks; Premium members can press Fast download)."
                                      : "Press the site's own Download button for this file. If the site asks you to sign in, sign in on its page here.");
        string head = lastDone != null ? $"Done: {lastDone} \u2713   Next: {a.FileName}  ({a.Bytes / 1048576.0:N1} MB)   -   {waiting.Count} left.\r\n"
                                       : $"Download: {a.FileName}  ({a.Bytes / 1048576.0:N1} MB)   -   {waiting.Count} left, {arriving.Count} arriving.\r\n";
        help.Text = head +
                    how + (Nexus.IsNexus(a)
                        ? " Free Nexus downloads go one at a time: this page stays while the file downloads (see its row on the left), and the next page opens by itself when it has finished."
                        : " The next page opens as soon as the file starts arriving; Setup saves and checks it by itself.");
    }

    /// <summary>For files the player fetched with their own browser (0.4): looks in a folder they pick for files of the build's
    /// sizes, checks each against the build's checksums and copies the right ones into the archive folder. Names do not matter.</summary>
    async Task UseOwnFilesAsync()
    {
        using var pick = new FolderBrowserDialog { Description = "Pick the folder your browser saved the files in", UseDescriptionForTitle = true,
                                                   InitialDirectory = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Downloads") };
        if (pick.ShowDialog(this) != DialogResult.OK) return;
        mine.Enabled = false; int found = 0;
        try
        {
            foreach (var f in Directory.EnumerateFiles(pick.SelectedPath))
            {
                try
                {
                    long n = new FileInfo(f).Length;
                    var cands = waiting.Where(a => a.Bytes == n && !arriving.Contains(a)).ToList();
                    if (cands.Count == 0) continue;
                    help.Text = "Checking " + Path.GetFileName(f) + " ...";
                    string sha = await Files.Sha256Async(f, CancellationToken.None);
                    var hit = cands.FirstOrDefault(a => a.Sha256 == sha);
                    if (hit == null || !waiting.Contains(hit)) continue;
                    var dest = Files.FinalPath(dir, hit);
                    if (!string.Equals(Path.GetFullPath(f), dest, StringComparison.OrdinalIgnoreCase)) await Task.Run(() => File.Copy(f, dest, true));
                    found++; Done(hit, "browser");
                }
                catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }   // still being written, or not readable: leave it
            }
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
        finally { mine.Enabled = true; }
        if (current != null && waiting.Contains(current)) Describe(current); else Next(null);
        MessageBox.Show(this, found == 0 ? "None of the files in that folder is one the build is still waiting for.\r\n\r\nThe name can differ, but the file must be exactly the build's version (same size and contents)."
                                         : $"{found} file{(found == 1 ? " was" : "s were")} checked and taken over. {waiting.Count} left.",
                        "Kotor Academy Setup", MessageBoxButtons.OK, MessageBoxIcon.Information);
    }

    void OnDownloadStarting(object? sender, CoreWebView2DownloadStartingEventArgs e)
    {
        var op = e.DownloadOperation;
        // which archive is this? the site's file name, else the announced size, else the page that is open
        string suggested = Path.GetFileName(e.ResultFilePath ?? "");
        long total = op.TotalBytesToReceive is { } t && t > 0 ? (long)t : -1;
        // 0.1.15: a file the browser starts again from the beginning (the site could not continue it) keeps its own row; matching it
        // by size went to the next file of the same size, whose row then said "downloading" although its page was never opened
        var target = waiting.FirstOrDefault(a => !arriving.Contains(a) && string.Equals(a.FileName, suggested, StringComparison.OrdinalIgnoreCase))
                     ?? waiting.FirstOrDefault(a => arriving.Contains(a) && string.Equals(a.FileName, suggested, StringComparison.OrdinalIgnoreCase))
                     ?? (total > 0 && waiting.Where(a => !arriving.Contains(a) && a.Bytes == total).ToList() is { Count: 1 } one ? one[0] : null)
                     ?? current;
        var tmp = Path.Combine(dir, $"browser_{Guid.NewGuid():N}.kjapart");
        e.ResultFilePath = tmp; e.Handled = true;   // no browser download bar; straight into the archive folder
        if (target != null) { arriving.Add(target); skipped.Remove(target); state[target] = "downloading"; lastDone = null; }
        downloadAt = DateTime.UtcNow;
        Note($"download started: \"{suggested}\" ({(total > 0 ? total.ToString("N0") + " bytes" : "size not given")}) from {Short(op.Uri)} -> " +
             (target == null ? "no matching file (kept apart)" : target.FileName + (target == current ? "" : " (not the page that is open)")));
        // 0.1.13: move on to the next page only once bytes arrive. 0.1.12 opened the next page inside this handler, while the site's
        // download was still being handed over; that navigation could cancel it (Dec 17: every Nexus Slow download "stopped").
        // 0.1.15: a Nexus Slow download keeps its page until it has finished (free Nexus downloads one at a time); other sites move on
        bool moveOn = target != null && target == current && !Nexus.IsNexus(target);
        int resumes = 0; long resumedAt = 0;
        string Mb(long b) => (b / 1048576.0).ToString("N0");
        DateTime speedAt = DateTime.UtcNow; long speedBytes = 0;
        long Total() => op.TotalBytesToReceive is { } t2 && t2 > 0 ? (long)t2 : target?.Bytes ?? 0;
        op.BytesReceivedChanged += (_, _) =>
        {
            if (target != null) progress?.Report(new ItemStatus(target, ItemState.Downloading, op.BytesReceived));
            if (target != null && DateTime.UtcNow - rowsAt > TimeSpan.FromSeconds(1))
            {
                rowsAt = DateTime.UtcNow;
                BeginInvoke(new Action(() =>
                {
                    if (!waiting.Contains(target) || !arriving.Contains(target)) return;
                    double sec = (DateTime.UtcNow - speedAt).TotalSeconds, mbs = sec > 0 ? (op.BytesReceived - speedBytes) / 1048576.0 / sec : 0;
                    speedAt = DateTime.UtcNow; speedBytes = op.BytesReceived;
                    state[target] = $"downloading {Mb(op.BytesReceived)} of {Mb(Total())} MB"; RefreshList();
                    if (current == target && Nexus.IsNexus(target))   // 0.1.15: the page of the file being downloaded says so, until it is checked
                        help.Text = $"Downloading {target.FileName}: {Mb(op.BytesReceived)} of {Mb(Total())} MB ({mbs:N1} MB/s) - keep this window open.\r\n" +
                                    "Free Nexus downloads go one at a time: the next file's page opens by itself when this one has been downloaded and checked.";
                    if (current == null && NexusBusy && Nexus.IsNexus(target)) Next(null);   // keeps the "one at a time" line current
                }));
            }
            if (moveOn && op.BytesReceived > 0)
            {
                moveOn = false;
                BeginInvoke(new Action(() => { if (target != null && current == target && arriving.Contains(target)) Next(current); }));
            }
        };
        op.StateChanged += async (_, _) =>
        {
            if (op.State == CoreWebView2DownloadState.Interrupted)
            {
                string why = op.InterruptReason.ToString();
                if (op.BytesReceived > resumedAt) resumes = 0;   // it received bytes since the last try: still alive, start counting again
                resumedAt = op.BytesReceived;
                if (op.CanResume && resumes < ResumeWaitSeconds.Length)
                {
                    int wait = ResumeWaitSeconds[resumes++];
                    if (target != null && waiting.Contains(target))
                    {
                        state[target] = $"paused at {Mb(op.BytesReceived)} of {Mb(Total())} MB - continuing in {wait} s"; RefreshList();
                        progress?.Report(new ItemStatus(target, ItemState.Interrupted, op.BytesReceived,
                            $"{why} at {op.BytesReceived:N0} of {Total():N0} bytes; resuming in {wait} s (try {resumes}/{ResumeWaitSeconds.Length})"));
                    }
                    await Task.Delay(TimeSpan.FromSeconds(wait));
                    if (IsDisposed || op.State != CoreWebView2DownloadState.Interrupted) return;
                    try { op.Resume(); return; }
                    catch (Exception e2) { why += " (resume failed: " + e2.Message + ")"; }   // could not resume after all: back in the queue below
                }
                if (target != null && waiting.Contains(target))
                {
                    // 0.1.15: back at the FRONT of the queue with the real reason, not at the end (the player is asked for it next, not
                    // after every other file); its page opens again and the player clicks again (never automatic)
                    arriving.Remove(target); stopped.Add(target); waiting.Remove(target); waiting.Insert(0, target);
                    string again = Nexus.IsNexus(target) ? "press Slow download again" : "press Download again";
                    state[target] = $"the site stopped it at {Mb(op.BytesReceived)} of {Mb(Total())} MB ({why}) - {again}" +
                                    (op.CanResume ? "" : "; it starts over");
                    progress?.Report(new ItemStatus(target, ItemState.Interrupted, op.BytesReceived,
                        $"{why} at {op.BytesReceived:N0} of {Total():N0} bytes; can resume={op.CanResume}; " +
                        $"{(resumes == 0 ? "no resume tried" : $"{resumes} resume tries used")}: first in the queue, its page opens again for a new click"));
                    if (current == null || current == target || !NexusBusy) Next(null); else RefreshList();
                }
                try { File.Delete(tmp); } catch (IOException) { }
                return;
            }
            if (op.State != CoreWebView2DownloadState.Completed) return;
            await MatchAsync(tmp, target);
        };
        RefreshList();
    }

    async Task MatchAsync(string tmp, ArchiveItem? target)
    {
        long n = new FileInfo(tmp).Length;
        var sizeMatches = waiting.Where(a => a.Bytes == n).ToList();
        if (target != null) progress?.Report(new ItemStatus(target, ItemState.Verifying, n));
        if (target != null && current == target) help.Text = $"Checking {target.FileName} ({n / 1048576.0:N0} MB) - keep this window open.";
        string sha = sizeMatches.Count > 0 ? await Files.Sha256Async(tmp, CancellationToken.None) : "";
        var hit = sizeMatches.FirstOrDefault(a => a.Sha256 == sha);
        if (target != null) arriving.Remove(target);
        if (hit == null)
        {
            File.Delete(tmp);
            if (target != null && waiting.Contains(target))
            {
                var echoesHint = EchoesDownloadHint(target);
                state[target] = echoesHint != null ? "choose .95d in the changelog" : "that was a different file - pick the one named here";
                Show(target);   // a wrong file stops the queue on that page until the player deals with it
                string message = echoesHint != null
                    ? $"Setup needs {EchoesDownloadName} from .95d ({target.Bytes:N0} bytes).\r\n\r\n{echoesHint}"
                    : $"The file that just downloaded is not the one the build uses.\r\n\r\nLook for: {target.FileName}  ({target.Bytes / 1048576.0:N1} MB)";
                MessageBox.Show(this, message, "Kotor Academy Setup", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            return;
        }
        File.Move(tmp, Files.FinalPath(dir, hit), true);
        if (target != null && target != hit && waiting.Contains(target)) state[target] = "waiting";
        Done(hit, "browser");
    }

    void Done(ArchiveItem hit, string how)
    {
        lastDone = hit.FileName;
        waiting.Remove(hit); state.Remove(hit); arriving.Remove(hit); skipped.Remove(hit); stopped.Remove(hit);
        progress?.Report(new ItemStatus(hit, ItemState.Done, hit.Bytes, how));
        if (hit == current || current == null || !waiting.Contains(current)) Next(null); else RefreshList();
    }


    /// <summary>Shows the window on its own UI thread (works from a console, WinForms or WPF caller) and returns what is still missing.</summary>
    public static Task<IReadOnlyCollection<ArchiveItem>> ShowQueueAsync(IEnumerable<ArchiveItem> items, string dir, IProgress<ItemStatus>? progress = null)
    {
        var tcs = new TaskCompletionSource<IReadOnlyCollection<ArchiveItem>>();
        var t = new Thread(() =>
        {
            try
            {
                Application.EnableVisualStyles(); using var f = new BrowserQueueForm(items, dir, progress); Application.Run(f);
                if (f.Error != null) foreach (var a in f.Remaining) progress?.Report(new ItemStatus(a, ItemState.Failed, 0, f.Error));
                tcs.SetResult(f.Remaining.ToList());
            }
            catch (Exception e) { tcs.SetException(e); }
        });
        t.SetApartmentState(ApartmentState.STA); t.IsBackground = true; t.Start();
        return tcs.Task;
    }

    /// <summary>Opens the window at once on its own UI thread and returns a queue the caller keeps feeding (0.4): the player can
    /// start clicking while the caller's automatic downloads are still running, and a file whose automatic download fails later
    /// joins the same window. Call <see cref="LiveQueue.Complete"/> when no more can come, then await <see cref="LiveQueue.Closed"/>.</summary>
    public static LiveQueue ShowLive(string dir, IProgress<ItemStatus>? progress = null)
    {
        var live = new LiveQueue();
        var t = new Thread(() =>
        {
            IReadOnlyCollection<ArchiveItem> left = [];
            try
            {
                Application.EnableVisualStyles(); using var f = new BrowserQueueForm([], dir, progress, live); live.Form = f; Application.Run(f);
                live.Gone = true; live.Form = null; live.Error = f.Error; left = f.Remaining.ToList();
                if (f.Error != null) foreach (var a in left) progress?.Report(new ItemStatus(a, ItemState.Failed, 0, f.Error));
            }
            catch (Exception e) { live.Gone = true; live.Form = null; live.Error = "the download window stopped: " + e.Message; }
            live.Done.TrySetResult(left);
        });
        t.SetApartmentState(ApartmentState.STA); t.IsBackground = true; t.Start();
        return live;
    }
}

/// <summary>The feed of a click window opened with <see cref="BrowserQueueForm.ShowLive"/>. Thread-safe.</summary>
public sealed class LiveQueue
{
    internal readonly System.Collections.Concurrent.ConcurrentQueue<ArchiveItem> Incoming = new();
    internal volatile bool NoMore, Gone;
    internal volatile BrowserQueueForm? Form;
    internal readonly TaskCompletionSource<IReadOnlyCollection<ArchiveItem>> Done = new(TaskCreationOptions.RunContinuationsAsynchronously);
    /// <summary>Set when the window could not start (for example the WebView2 runtime is missing) or stopped.</summary>
    public string? Error { get; internal set; }
    /// <summary>Completes when the window has closed, with what was still waiting in it.</summary>
    public Task<IReadOnlyCollection<ArchiveItem>> Closed => Done.Task;
    /// <summary>Hands one more archive to the window. False when the window has already closed (the caller opens a new one).</summary>
    public bool Add(ArchiveItem a) { if (Gone) return false; Incoming.Enqueue(a); Form?.Pump(); return !Gone; }
    /// <summary>No more archives will come: the window closes by itself once everything in it is done.</summary>
    public void Complete() { NoMore = true; Form?.Pump(); }
}
