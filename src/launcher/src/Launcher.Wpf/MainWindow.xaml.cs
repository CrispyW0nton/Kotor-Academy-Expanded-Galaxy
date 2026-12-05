using System.ComponentModel;
using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using Kja.Reporter;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

public partial class MainWindow : Window
{
    public const string ProductTitle = "Kotor Academy: Expanded Galaxy";
    private readonly LauncherOptions options;
    private readonly bool review;
    private readonly CampaignCatalog campaigns;
    private Campaign selected;
    private bool busy, sessionDetached, windowClosed;
    private CancellationTokenSource? launchObserver;
    private LauncherAudio? audio;
    private ControllerNavigation? controller;
    private IInputElement? previousFocus;

    public MainWindow(LauncherOptions options) : this(options, false, null) { }
    internal MainWindow(LauncherOptions options, bool review, CampaignCatalog? catalog)
    {
        this.options = options; this.review = review;
        campaigns = catalog ?? CampaignCatalog.Disabled(options.Game);
        selected = campaigns.Kotor2;
        InitializeComponent();
        var work = SystemParameters.WorkArea;
        double scale = Math.Min(1, Math.Min((work.Width - 24) / 600, (work.Height - 24) / 736));
        Width = Math.Max(MinWidth, 600 * scale); Height = Math.Max(MinHeight, 736 * scale);
        RefreshCampaigns();
        if (!review)
        {
            try
            {
                if (Kja.Reporter.InstalledRelease.Read(options.Game).Version is { Length: > 0 } version)
                {
                    BuildText.Text = "Kotor Academy " + version + " (beta)";   // v020: always on the main screen
                    if (SetupStartup.Newest is { } newest && SetupStartup.Newer(newest, version))
                        BuildText.Text += "  \u00b7  update available: " + newest.Replace("beta-", "");
                }
            }
            catch (Exception error) when (Expected(error) || error is System.Text.Json.JsonException or KeyNotFoundException or FormatException) { }
        }
        AddHandler(ButtonBase.ClickEvent, new RoutedEventHandler((_, _) => { if (!busy) audio?.Click(); }));
        AddHandler(Keyboard.GotKeyboardFocusEvent, new KeyboardFocusChangedEventHandler((_, e) =>
        { if (e.NewFocus is FrameworkElement element) { element.BringIntoView(); if (element is ButtonBase && !busy) audio?.Hover(); } }));
        PreviewKeyDown += HandleKeys;
        Closing += OnClosing;
        Closed += (_, _) =>
        {
            windowClosed = true;
            launchObserver?.Cancel();
            controller?.Dispose();
            audio?.Dispose();
        };
        Loaded += async (_, _) =>
        {
            if (review) return;
            K2Button.Focus();
            _ = ShowWorkshopBanner();   // v019
            if (SetupStartup.RunningHelper is int helper) { _ = WaitForUpdate(helper); return; }   // v020
            audio = new LauncherAudio();
            controller = new(() => IsActive && !busy, Navigate);
            SetModsBusy(true);
            try { await MarkModsAware(); }
            finally { SetModsBusy(false); }
            if (options.Verify) await RunBackend("verify-files");
            else if (!SetupStartup.HoldStorage && await UseStorageMaintenance() && !busy) StartStorageMaintenance();
        };
    }

    private void RefreshCampaigns()
    {
        K1Button.IsEnabled = !busy && campaigns.Kotor1 != null;
        PlayButton.Content = "Play " + selected.Name;
        System.Windows.Automation.AutomationProperties.SetName(PlayButton, "Play " + selected.Name);
        K2Button.Content = selected == campaigns.Kotor2 ? "KOTOR II · selected" : "KOTOR II";
        K1Button.Content = campaigns.Kotor1 == null ? "KOTOR I · unavailable" : selected == campaigns.Kotor1 ? "KOTOR I · selected" : "KOTOR I";
        StatusText.Text = campaigns.Warning ?? "Ready · " + selected.Name + (options.Mode == "playtest" ? " · strict playtest" : " · player");
        StatusText.ToolTip = StatusText.Text;
        K1Button.ToolTip = campaigns.Kotor1 == null ? campaigns.Warning ?? "The separate KOTOR I build needs approval." : null;
        System.Windows.Automation.AutomationProperties.SetHelpText(K1Button, campaigns.Kotor1 == null ? "Coming soon. Available after the KOTOR I campaign gate passes." : "Select KOTOR I campaign");
    }
    private void SelectK2(object sender, RoutedEventArgs e) { selected = campaigns.Kotor2; RefreshCampaigns(); }
    private void SelectK1(object sender, RoutedEventArgs e) { if (campaigns.Kotor1 != null) { selected = campaigns.Kotor1; RefreshCampaigns(); } }
    private CancellationTokenSource? storageCancel;
    private void StartStorageMaintenance()
    {
        string root;
        try { root = System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(options.Game))!; }
        catch (Exception error) when (error is ArgumentException or NotSupportedException or PathTooLongException) { return; }
        if (options.Mode != "player" || !StorageMaintenance.Needed(root) || SessionHandoff.ActiveSessionMessage(options.Game) is not null) return;
        var cancel = storageCancel = new CancellationTokenSource();
        var progress = new Progress<string>(text => { if (!busy && !windowClosed) StatusText.Text = text; });
        storageMaintenance = Task.Run(async () =>
        {
            try
            {
                string line = await StorageMaintenance.RunAsync(root, progress, cancel.Token);   // v016: the line carries its own wording
                await Dispatcher.InvokeAsync(() => { if (!busy && !windowClosed) StatusText.Text = line; });
            }
            catch (OperationCanceledException) { }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidOperationException) { }
        });
    }

    private bool discordTipShown;
    private async void Play(object sender, RoutedEventArgs e)
    {
        storageCancel?.Cancel();
        if (!review && !busy && !discordTipShown && DiscordTip.ShouldShow()) { discordTipShown = true; ShowDiscordTip(); return; }
        await RunBackend("launch");
    }
    private void ShowDiscordTip()
    {
        ShowPage("Discord is running");
        PageContent.Children.Add(Paragraph("If the game closes at start with a \"Runtime Error\" box, that is Discord's in-game overlay hooking into the game. " +
            "Turn the overlay off for Kotor Academy (Discord: User Settings > Game Overlay), or press Play again."));
        var never = new CheckBox { Content = "Don't show this again", IsChecked = false };
        PageContent.Children.Add(never);
        var play = Action("Play " + selected.Name, async () => { if (never.IsChecked == true) DiscordTip.TurnOff(); await RunBackend("launch"); });
        play.Focus();
    }
    private void Configure(object sender, RoutedEventArgs e)
    {
        try
        {
            if (review) { ShowSettings(null, new(1920, 1080, true, true, true, true, 90)); return; }
            BackendRunner.RequireGamesClosed();
            var store = new SettingsStore(selected.GameRoot);
            ShowSettings(store, store.Values);
        }
        catch (Exception error) when (Expected(error)) { ShowMessage("Configure", error.Message); }
    }
    private async void Verify(object sender, RoutedEventArgs e) { if (!busy) await ShowVerify(); }
    private void Credits(object sender, RoutedEventArgs e) => ShowCredits();
    private void Exit(object sender, RoutedEventArgs e) { if (!review) Close(); }
    private void Minimize(object sender, RoutedEventArgs e) { if (!review) WindowState = WindowState.Minimized; }
    private void DragHeader(object sender, MouseButtonEventArgs e)
    { if (!review && e.ChangedButton == MouseButton.Left && e.OriginalSource is not Button) DragMove(); }
    private void OnClosing(object? sender, CancelEventArgs e)
    {
        if (!busy || sessionDetached) return;
        e.Cancel = true;
        CloseStatus.BringIntoView();
    }

    private void ShowPage(string title)
    {
        if (Overlay.Visibility != Visibility.Visible) previousFocus = Keyboard.FocusedElement;
        PageTitle.Text = title; PageContent.Children.Clear(); PageScroll.ScrollToTop();
        SetCloseMessage("");
        Overlay.Visibility = Visibility.Visible;
        ArtCanvas.IsEnabled = false; K1Button.IsEnabled = K2Button.IsEnabled = false;
        BackButton.Focus();
    }
    private void Back(object sender, RoutedEventArgs e) => GoBack();
    private void GoBack()
    {
        if (busy || Overlay.Visibility != Visibility.Visible) return;
        Overlay.Visibility = Visibility.Collapsed; ArtCanvas.IsEnabled = true; K2Button.IsEnabled = true;
        RefreshCampaigns();
        if (previousFocus is UIElement element && element.IsEnabled && element.IsVisible) element.Focus();
        else PlayButton.Focus();
    }
    private static TextBlock Paragraph(string text, double size = 14) => new()
    { Text = text, FontSize = size, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 12), LineHeight = size * 1.45 };
    private Button Action(string text, Action action)
    {
        var button = new Button { Content = text, HorizontalAlignment = HorizontalAlignment.Stretch };
        button.Click += (_, _) => action(); PageContent.Children.Add(button); return button;
    }
    private TextBox ShowMessage(string title, string text)
    {
        ShowPage(title);
        var box = new TextBox { Text = text, IsReadOnly = true, TextWrapping = TextWrapping.Wrap,
            BorderThickness = new Thickness(0), MinHeight = 80, MaxLength = 65536, AcceptsReturn = true };
        PageContent.Children.Add(box); return box;
    }
    private async Task ShowVerify()
    {
        ShowPage("Verify / Repair");
        PageContent.Children.Add(Paragraph("Verify checks all installed files. It can take several minutes. Play uses the separate bounded launch check."));
        Action("Verify all installed files", async () => await RunBackend("verify-files"));
        Action("Check all mod files", async () => await RunBackend("verify-mods"));
        bool hasMods = false;
        if (!review)
        {
            SetModsBusy(true);
            try { hasMods = await HasPlayerMods(); }
            catch (Exception error) when (ModsError(error)) { PageContent.Children.Add(Paragraph(error.Message)); }
            finally { SetModsBusy(false); }
        }
        Action(hasMods ? "Unapply mods, repair, reapply" : "Repair KJA runtime files · keep backups",
            async () => await RunBackend("repair"));
        PageContent.Children.Add(Paragraph("Repair", 18));
        PageContent.Children.Add(Paragraph(hasMods
            ? "The launcher unapplies your mods and opens Setup. Choose Install / Repair for this installation, then close Setup to reapply your mods."
            : "Repair restores only missing or changed KJA runtime files from the reviewed local package and retains displaced files in a versioned backup. It runs only when you choose Repair. Saves and settings are preserved. Other mod content stays in place."));
        PageContent.Children.Add(Paragraph("This launcher does not download or replace game content. Verification does not clear missing runtime admission requirements.", 12));
    }
    private void ShowCredits()
    {
        ShowPage("Links / Credits");
        Action("Join the Discord", () =>
        {
            if (review) return;
            try { System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo("https://discord.gg/zyU7su59Hd") { UseShellExecute = true })?.Dispose(); }
            catch (System.ComponentModel.Win32Exception) { StatusText.Text = "Discord: https://discord.gg/zyU7su59Hd"; }
        });
        var text = new StringBuilder(ProductTitle + "\n\n" +
            "Launcher design, artwork and original audio: Thor110. Adapted at his request.\n" +
            "Kotor Academy: Kaigen Interactive and contributors.\n" +
            "o2k / KJK: holster system and contributions.\n\n");
        using var stream = Assets.Open("Credits.json"); using var json = JsonDocument.Parse(stream);
        foreach (var component in json.RootElement.GetProperty("components").EnumerateArray())
        {
            string names = string.Join(", ", component.GetProperty("authors").EnumerateArray().Select(x => x.GetString()));
            text.AppendLine(component.GetProperty("title").GetString() + (names.Length > 0 ? ": " + names : ""));
        }
        PageContent.Children.Add(Paragraph(text.ToString(), 13));
    }
    private void ShowSettings(SettingsStore? store, PlayerSettings value)
    {
        ShowPage("Configure");
        PageContent.Children.Add(Paragraph(selected.Name + " · changes apply at the next game start", 12));
        var presets = new[] { (1280, 720), (1600, 900), (1920, 1080), (2560, 1440), (3840, 2160) };
        int preset = Array.FindIndex(presets, p => p.Item1 == value.Width && p.Item2 == value.Height);
        var resolution = new TextBlock { Text = "Resolution", FontSize = 17 }; PageContent.Children.Add(resolution);
        var dimensions = new Grid(); dimensions.ColumnDefinitions.Add(new()); dimensions.ColumnDefinitions.Add(new());
        PageContent.Children.Add(dimensions);
        TextBox Field(string name, int number)
        {
            var stack = new StackPanel { Margin = new Thickness(0, 5, 12, 5) };
            Grid.SetColumn(stack, dimensions.Children.Count); dimensions.Children.Add(stack);
            stack.Children.Add(Paragraph(name, 12));
            var box = new TextBox { Text = number.ToString(CultureInfo.InvariantCulture), MaxLength = 5 };
            System.Windows.Automation.AutomationProperties.SetName(box, name); stack.Children.Add(box); return box;
        }
        var width = Field("Width · 640–7680", value.Width); var height = Field("Height · 480–4320", value.Height);
        void Preset(int direction)
        {
            preset = (preset + direction + presets.Length) % presets.Length;
            width.Text = presets[preset].Item1.ToString(CultureInfo.InvariantCulture);
            height.Text = presets[preset].Item2.ToString(CultureInfo.InvariantCulture);
        }
        var presetRow = new Grid(); presetRow.ColumnDefinitions.Add(new()); presetRow.ColumnDefinitions.Add(new());
        PageContent.Children.Add(presetRow);
        var previous = new Button { Content = "‹ Previous preset", Margin = new Thickness(0, 4, 6, 8) };
        var next = new Button { Content = "Next preset ›", Margin = new Thickness(6, 4, 0, 8) };
        previous.Click += (_, _) => Preset(-1); next.Click += (_, _) => Preset(1);
        Grid.SetColumn(next, 1); presetRow.Children.Add(previous); presetRow.Children.Add(next);
        CheckBox Check(string name, bool enabled)
        {
            var check = new CheckBox { Content = name, IsChecked = enabled };
            PageContent.Children.Add(check); return check;
        }
        var fullscreen = Check("Fullscreen (off = windowed)", value.Fullscreen);
        var live = Check("JKA mode (off = KOTOR mode)", value.LiveCombat);
        var hud = Check("Action HUD", value.ActionHud); var prompts = Check("Interaction prompts", value.InteractionPrompts);
        PageContent.Children.Add(Paragraph("First-person field of view · 60–120", 12));
        var fovText = new TextBlock { Text = value.FirstPersonFov.ToString(CultureInfo.InvariantCulture) };
        var fov = new Slider { Minimum = 60, Maximum = 120, TickFrequency = 1, IsSnapToTickEnabled = true, Value = value.FirstPersonFov, Margin = new Thickness(2, 10, 2, 10) };
        System.Windows.Automation.AutomationProperties.SetName(fov, "First-person field of view");
        fov.ValueChanged += (_, _) => fovText.Text = ((int)fov.Value).ToString(CultureInfo.InvariantCulture);
        PageContent.Children.Add(fovText); PageContent.Children.Add(fov);
        PageContent.Children.Add(Paragraph("Saving keeps versioned backups beside both settings files. Other settings and comments are preserved.", 12));
        var feedback = Paragraph("", 12); PageContent.Children.Add(feedback);
        Action("Save settings", () =>
        {
            if (review) { feedback.Text = "Review mode · saving is disabled."; return; }
            try
            {
                if (!int.TryParse(width.Text, NumberStyles.None, CultureInfo.InvariantCulture, out int w) ||
                    !int.TryParse(height.Text, NumberStyles.None, CultureInfo.InvariantCulture, out int h))
                    throw new ArgumentException("Enter whole numbers for width and height.");
                BackendRunner.RequireGamesClosed();
                var settings = new PlayerSettings(w, h, fullscreen.IsChecked == true, live.IsChecked == true, hud.IsChecked == true, prompts.IsChecked == true, (int)fov.Value);
                store!.Save(settings); GoBack(); StatusText.Text = "Settings saved · applies at next start";
            }
            catch (Exception error) when (Expected(error)) { feedback.Text = error.Message; feedback.BringIntoView(); }
        });
    }

    private Button ShowLaunchFailure(string output)
    {
        ShowMessage("Could not start " + selected.Name, output);
        var retry = Action("Retry", async () => await RunBackend("launch"));
        PageContent.Children.Remove(retry);
        PageContent.Children.Insert(0, retry);
        return retry;
    }

    private async Task RunBackend(string operation)
    {
        if (busy) return;
        if (review) { ShowMessage("Review mode", "Backend and game processes are disabled in review mode."); return; }

        bool launch = operation == "launch";
        string checkTitle = operation == "repair" ? "Repairing files" : "Verifying files";
        string title = launch ? "Starting " + selected.Name : checkTitle;
        string starting = launch ? "Preparing the session for " + selected.Name + "…" : "Checking " + selected.Name + "…";
        SetModsBusy(true);
        audio?.Stop();
        var liveBox = ShowMessage(title, starting);
        SetCloseMessage(launch ? "Wait while the backend opens its session log."
            : "Wait for this file operation to finish before closing the launcher.");
        BackButton.IsEnabled = false;

        using var observer = new CancellationTokenSource();
        launchObserver = observer;
        Button? retry = null;
        try
        {
            var profile = PortableProfile.Open();
            if (launch && selected.Id == "k2" && DeltaEnabled) await ApplyQueuedDelta();
            bool hasMods = await HasPlayerMods();
            if (operation == "repair")
            {
                if (!hasMods) throw new IOException("Use Setup to repair the paired installation.");
                await RepairWithPlayerMods();
                ShowMessage("Setup closed", "Player mods reapplied. Run Verify to check the repaired installation.");
                return;
            }
            InstalledRelease? trial = launch && hasMods && selected.Id == "k2" ? PendingPlayerModTrial() : null;
            if (trial is not null && NativeUpdateIdle())
            {
                await StopStorageForMods();
                ModsProgress("Unapplying player mods for the updated game’s first launch…");
                await ModMaintenance.SuspendAsync();
            }
            string command = launch ? "portable-play" : "portable-verify";
            var plan = profile.Plan(command, selected.Id);
            var result = await BackendRunner.RunAsync(plan, line =>
            {
                Dispatcher.InvokeAsync(() =>
                {
                    if (windowClosed) return;
                    if (line == "@portable-window-ready")
                    {
                        if (trial is not null) Hide();
                        else
                        {
                            sessionDetached = true;
                            Close();
                        }
                        return;
                    }
                    if (liveBox.Text.Length > 24000) liveBox.Text = liveBox.Text[^16000..];
                    liveBox.AppendText(line + Environment.NewLine);
                    liveBox.ScrollToEnd();
                });
            });
            if (windowClosed) return;
            if (trial is not null)
            {
                await FinishPlayerModTrial(trial, result);
                if (result.ExitCode == 0)
                {
                    sessionDetached = true;
                    Close();
                    return;
                }
                if (!IsVisible) Show();
            }
            if (launch) { retry = ShowLaunchFailure(result.Output); return; }
            if (hasMods) result = (await PlayerModState.VerifyAsync(ModsSetup.InstallRoot)).Annotate(result);
            ShowMessage(result.ExitCode == 0 ? "File operation complete" : "File operation needs attention",
                string.IsNullOrWhiteSpace(result.Output) ? "Setup backend exit code " + result.ExitCode : result.Output);
        }
        catch (OperationCanceledException) when (windowClosed) { }
        catch (Exception error) when (ModsError(error))
        {
            if (!windowClosed)
            {
                if (!IsVisible && launch) Show();
                if (launch) retry = ShowLaunchFailure(error.Message + "\n\nSession log unavailable.");
                else ShowMessage("Setup unavailable", error.Message);
            }
        }
        finally
        {
            launchObserver = null;
            sessionDetached = false;
            if (!windowClosed)
            {
                SetModsBusy(false);
                (retry ?? BackButton).Focus();
            }
        }
    }

    private void SetCloseMessage(string message)
    {
        CloseStatus.Text = message;
        CloseStatus.Visibility = message.Length == 0 ? Visibility.Collapsed : Visibility.Visible;
    }
    /// <summary>v019 (director Dec 5): KOTOR II Steam Workshop items load into the game Kotor Academy runs through; say so at
    /// every start. Play is never refused for them.</summary>
    /// <summary>v020: an update from an earlier start is still running: Play and Verify wait for it.</summary>
    private async Task WaitForUpdate(int pid)
    {
        PlayButton.IsEnabled = false; VerifyButton.IsEnabled = false;
        try
        {
            using var process = System.Diagnostics.Process.GetProcessById(pid);
            await process.WaitForExitAsync();
        }
        catch (Exception error) when (error is ArgumentException or InvalidOperationException or System.ComponentModel.Win32Exception) { }
        if (windowClosed) return;
        PlayButton.IsEnabled = true; VerifyButton.IsEnabled = true;
        StatusText.Text = "The update finished. Close the launcher and open it again.";
    }

    private async Task ShowWorkshopBanner()
    {
        IReadOnlyList<string> items;
        try { items = await Task.Run(WorkshopCheck.Items); }
        catch (Exception error) when (Expected(error)) { return; }
        if (windowClosed || items.Count == 0) return;
        WorkshopText.Text = WorkshopCheck.Text(items.Count);
        WorkshopBanner.Visibility = Visibility.Visible;
    }

    private void OpenWorkshop(object sender, RoutedEventArgs e)
    {
        try { System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(WorkshopCheck.Page) { UseShellExecute = true })?.Dispose(); }
        catch (Exception error) when (Expected(error)) { StatusText.Text = "Open Steam, then Workshop > Subscribed items for KOTOR II, and unsubscribe."; }
    }

    private static bool Expected(Exception error) => error is IOException or InvalidDataException or UnauthorizedAccessException or ArgumentException or Win32Exception or InvalidOperationException;

    private void HandleKeys(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Escape) { GoBack(); e.Handled = true; return; }
        if (Keyboard.Modifiers != ModifierKeys.None || Keyboard.FocusedElement is TextBox or Slider or ListBoxItem or ComboBox or ComboBoxItem) return;
        var action = e.Key switch { Key.Up => NavigationAction.Previous, Key.Down => NavigationAction.Next,
            Key.Left => NavigationAction.Left, Key.Right => NavigationAction.Right, _ => (NavigationAction?)null };
        if (action != null) { Navigate(action.Value); e.Handled = true; }
    }
    internal void Navigate(NavigationAction action)
    {
        if (busy) return;
        if (action == NavigationAction.Back) { GoBack(); return; }
        if (action == NavigationAction.Accept)
        {
            if (Keyboard.FocusedElement is Button button && button.IsEnabled) button.RaiseEvent(new RoutedEventArgs(ButtonBase.ClickEvent));
            else if (Keyboard.FocusedElement is CheckBox check) check.IsChecked = check.IsChecked != true;
            return;
        }
        if (Keyboard.FocusedElement is Slider slider && action is NavigationAction.Left or NavigationAction.Right)
        { slider.Value += action == NavigationAction.Left ? -1 : 1; return; }
        var direction = action is NavigationAction.Previous or NavigationAction.Left ? FocusNavigationDirection.Previous : FocusNavigationDirection.Next;
        if (Keyboard.FocusedElement is UIElement focused) focused.MoveFocus(new TraversalRequest(direction));
        else (Overlay.Visibility == Visibility.Visible ? BackButton : PlayButton).Focus();
    }

    // Offscreen-only harness surface. No window display, desktop input, save, audio or process start.
    internal void ReviewPage(string page)
    {
        if (!review) throw new InvalidOperationException("Review mode required.");
        if (page == "settings") ShowSettings(null, new(1920, 1080, true, true, true, true, 90));
        else if (page == "updates") CheckUpdates(this, new RoutedEventArgs());
        else if (page == "credits") ShowCredits();
        else if (page == "delta") OpenDeltaWindow();
        else if (page == "verify") _ = ShowVerify();
        else if (page == "refusal") ShowMessage("Expanded Galaxy", "Campaign startup is blocked: bridge078 recognizes the selection, but its native resource, save and identity adapters are unqualified. No game was started.");
        else if (page != "main") throw new ArgumentException("Unknown review page.");
    }
    internal void ReviewLaunchFailure(string result)
    {
        if (!review) throw new InvalidOperationException("Review mode required.");
        ShowLaunchFailure(result);
    }
    internal Window? ReviewDelta => deltaWindow;
    internal void HoverSound() { if (!busy) audio?.Hover(); }
}
