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
/// (%LOCALAPPDATA%\KotorAcademy\SetupBrowser). A Nexus Premium member can paste their own API key instead and the Nexus files
/// download without clicks.</summary>
public sealed class BrowserQueueForm : Form
{
    readonly List<ArchiveItem> waiting; readonly string dir; readonly IProgress<ItemStatus>? progress;
    readonly WebView2 web = new() { Dock = DockStyle.Fill };
    readonly ListBox list = new() { Dock = DockStyle.Left, Width = 380, IntegralHeight = false, HorizontalScrollbar = true };
    readonly Label help = new() { Dock = DockStyle.Top, Height = 64, Padding = new Padding(10, 8, 10, 4), Font = new Font("Segoe UI", 10f) };
    readonly Button skip = new() { Text = "Skip this one", AutoSize = true }, again = new() { Text = "Open the page again", AutoSize = true };
    readonly FlowLayoutPanel nexusBar = new() { Dock = DockStyle.Top, Height = 38, Padding = new Padding(8, 5, 8, 0), Visible = false };
    readonly TextBox keyBox = new() { Width = 300, UseSystemPasswordChar = true };
    readonly Button keyUse = new() { Text = "Download my Nexus files", AutoSize = true }, keyPage = new() { Text = "Show my API key page", AutoSize = true };
    readonly Label keyNote = new() { AutoSize = true, Padding = new Padding(6, 6, 0, 0) };
    readonly Dictionary<ArchiveItem, string> state = new();
    readonly HashSet<ArchiveItem> arriving = new(), skipped = new();
    readonly System.Windows.Forms.Timer closeTimer = new() { Interval = 2500 };
    ArchiveItem? current;
    public IReadOnlyCollection<ArchiveItem> Remaining => waiting;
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

    public BrowserQueueForm(IEnumerable<ArchiveItem> items, string dir, IProgress<ItemStatus>? progress = null)
    {
        waiting = items.ToList(); this.dir = Path.GetFullPath(dir); this.progress = progress;   // WebView2 needs an absolute download path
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
        Style(again); Style(skip); Style(keyUse, primary: true); Style(keyPage);
        bar.Controls.AddRange([again, skip]);
        nexusBar.BackColor = PanelBg; nexusBar.Height = 44; nexusBar.Padding = new Padding(10, 6, 8, 0);
        keyBox.BackColor = Well; keyBox.ForeColor = Ink; keyBox.BorderStyle = BorderStyle.FixedSingle; keyBox.Margin = new Padding(3, 5, 6, 0);
        keyNote.ForeColor = Gold; keyNote.BackColor = PanelBg;
        nexusBar.Controls.AddRange([new Label { Text = "Nexus Premium member? Paste your personal API key:", AutoSize = true, Padding = new Padding(0, 8, 4, 0), ForeColor = Ink, BackColor = PanelBg }, keyBox, keyUse, keyPage, keyNote]);
        Controls.Add(web); Controls.Add(list); Controls.Add(nexusBar); Controls.Add(help); Controls.Add(rule); Controls.Add(head); Controls.Add(bar);
        foreach (var a in waiting) state[a] = "waiting";
        list.SelectedIndexChanged += (_, _) => { if (list.SelectedIndex >= 0 && list.SelectedIndex < waiting.Count && waiting[list.SelectedIndex] != current) Show(waiting[list.SelectedIndex]); };
        skip.Click += (_, _) => { if (current != null) skipped.Add(current); Next(current); };
        again.Click += (_, _) => { if (current != null) Show(current); };
        keyPage.Click += (_, _) => web.CoreWebView2?.Navigate("https://next.nexusmods.com/settings/api-keys");
        keyUse.Click += async (_, _) => await UseNexusKeyAsync();
        closeTimer.Tick += (_, _) => { closeTimer.Stop(); if (waiting.Count == 0) Close(); };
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
        web.CoreWebView2.NewWindowRequested += (_, e) => { e.Handled = true; web.CoreWebView2.Navigate(e.Uri); };   // keep pop-ups in this window
        nexusBar.Visible = waiting.Any(Nexus.IsNexus);
        RefreshList(); Next(null);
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
            help.Text = "All downloads are done. This window closes by itself."; current = null; RefreshList(); closeTimer.Start(); return;
        }
        int start = after == null ? 0 : waiting.IndexOf(after) + 1;
        var order = waiting.Skip(start).Concat(waiting.Take(start)).Where(a => !arriving.Contains(a)).ToList();
        var pick = order.FirstOrDefault(a => !skipped.Contains(a)) ?? order.FirstOrDefault(a => a != after) ?? order.FirstOrDefault();
        if (pick == null)
        {
            current = null; RefreshList();
            help.Text = $"Nothing left to click: {arriving.Count} file{(arriving.Count == 1 ? " is" : "s are")} still downloading. This window closes by itself when they are checked.";
            return;
        }
        Show(pick);
    }

    void Show(ArchiveItem a)
    {
        current = a;
        string how = Nexus.IsNexus(a) ? "Press SLOW DOWNLOAD on this page (sign in to Nexus here first if it asks; Premium members can press Fast download)."
                                      : "Press the site's own Download button for this file. If the site asks you to sign in, sign in on its page here.";
        help.Text = $"Download: {a.FileName}  ({a.Bytes / 1048576.0:N1} MB)   -   {waiting.Count} left, {arriving.Count} arriving.\r\n" +
                    how + " The next page opens as soon as the file starts arriving; Setup saves and checks it by itself.";
        RefreshList();
        web.CoreWebView2?.Navigate(Catalog.BrowserPage(a));
    }

    void OnDownloadStarting(object? sender, CoreWebView2DownloadStartingEventArgs e)
    {
        var op = e.DownloadOperation;
        // which archive is this? the site's file name, else the announced size, else the page that is open
        string suggested = Path.GetFileName(e.ResultFilePath ?? "");
        long total = op.TotalBytesToReceive is { } t && t > 0 ? (long)t : -1;
        var target = waiting.FirstOrDefault(a => !arriving.Contains(a) && string.Equals(a.FileName, suggested, StringComparison.OrdinalIgnoreCase))
                     ?? (total > 0 && waiting.Where(a => !arriving.Contains(a) && a.Bytes == total).ToList() is { Count: 1 } one ? one[0] : null)
                     ?? current;
        var tmp = Path.Combine(dir, $"browser_{Guid.NewGuid():N}.kjapart");
        e.ResultFilePath = tmp; e.Handled = true;   // no browser download bar; straight into the archive folder
        if (target != null) { arriving.Add(target); skipped.Remove(target); state[target] = "downloading"; }
        op.BytesReceivedChanged += (_, _) => { if (target != null) progress?.Report(new ItemStatus(target, ItemState.Downloading, op.BytesReceived)); };
        op.StateChanged += async (_, _) =>
        {
            if (op.State == CoreWebView2DownloadState.Interrupted)
            {
                if (target != null && waiting.Contains(target))
                {
                    // a failed download stops on that file until the player deals with it; it is never retried by itself
                    arriving.Remove(target); state[target] = "stopped - press Open the page again";
                    if (current == null)
                    {
                        current = target;
                        help.Text = $"The download of {target.FileName} stopped before it finished ({op.InterruptReason}).\r\n" +
                                    "Press 'Open the page again' to retry it, or 'Skip this one'.";
                    }
                    RefreshList();
                }
                try { File.Delete(tmp); } catch (IOException) { }
                return;
            }
            if (op.State != CoreWebView2DownloadState.Completed) return;
            await MatchAsync(tmp, target);
        };
        if (target != null && target == current) Next(current); else RefreshList();   // move on while it arrives
    }

    async Task MatchAsync(string tmp, ArchiveItem? target)
    {
        long n = new FileInfo(tmp).Length;
        var sizeMatches = waiting.Where(a => a.Bytes == n).ToList();
        if (target != null) progress?.Report(new ItemStatus(target, ItemState.Verifying, n));
        string sha = sizeMatches.Count > 0 ? await Files.Sha256Async(tmp, CancellationToken.None) : "";
        var hit = sizeMatches.FirstOrDefault(a => a.Sha256 == sha);
        if (target != null) arriving.Remove(target);
        if (hit == null)
        {
            File.Delete(tmp);
            if (target != null && waiting.Contains(target))
            {
                state[target] = "that was a different file - pick the one named here";
                Show(target);   // a wrong file stops the queue on that page until the player deals with it
                MessageBox.Show(this, $"The file that just downloaded is not the one the build uses.\r\n\r\nLook for: {target.FileName}  ({target.Bytes / 1048576.0:N1} MB)",
                                "Kotor Academy Setup", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            return;
        }
        File.Move(tmp, Files.FinalPath(dir, hit), true);
        if (target != null && target != hit && waiting.Contains(target)) state[target] = "waiting";
        Done(hit, "browser");
    }

    void Done(ArchiveItem hit, string how)
    {
        waiting.Remove(hit); state.Remove(hit); arriving.Remove(hit); skipped.Remove(hit);
        progress?.Report(new ItemStatus(hit, ItemState.Done, hit.Bytes, how));
        if (hit == current || current == null || !waiting.Contains(current)) Next(null); else RefreshList();
    }

    /// <summary>Premium path: the player's own key, used for this run only (kept in memory, sent only to api.nexusmods.com).</summary>
    async Task UseNexusKeyAsync()
    {
        var key = keyBox.Text.Trim();
        if (key.Length == 0) { keyNote.Text = "Paste the key first (the button on the right opens the page that shows it)."; return; }
        var items = waiting.Where(a => Nexus.IsNexus(a) && !arriving.Contains(a)).ToList();
        if (items.Count == 0) return;
        keyUse.Enabled = false; keyNote.Text = "Checking the key with Nexus...";
        try
        {
            using var http = HttpFetcher.CreateClient();
            foreach (var a in items) { arriving.Add(a); state[a] = "Nexus Premium download"; }
            if (current != null && items.Contains(current)) Next(current); else RefreshList();
            var ui = new Progress<ItemStatus>(s =>
            {
                if (s.State == ItemState.Done) Done(s.Item, "nexus premium");
                else progress?.Report(s);
            });
            var (left, message) = await NexusApi.FetchAllAsync(http, key, items, dir, ui, CancellationToken.None);
            keyNote.Text = message;
            foreach (var (a, why) in left)
                if (waiting.Contains(a)) { arriving.Remove(a); state[a] = "waiting"; }
            if (current == null) Next(null); else RefreshList();
        }
        catch (Exception e) { keyNote.Text = "Nexus download stopped: " + e.Message; foreach (var a in items) arriving.Remove(a); RefreshList(); }
        finally { keyBox.Clear(); keyUse.Enabled = true; }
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
}
