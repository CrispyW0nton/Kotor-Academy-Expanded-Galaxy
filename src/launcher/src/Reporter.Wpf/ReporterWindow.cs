using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using Microsoft.Win32;
using Kja.Reporter;

namespace Kja.Reporter.Wpf;

public sealed class ReporterWindow : Window
{
    private readonly ReporterHostOptions options;
    private readonly TextBox title = Ui.Box(100, false), description = Ui.Box(6000), steps = Ui.Box(6000);
    private readonly ComboBox category = new() { ItemsSource = ReportFactory.Categories, SelectedIndex = 0, MinHeight = 30 };
    private readonly TextBox preview = Ui.Box(0), wire = Ui.Box(0), destination = Ui.Box(0);
    private readonly CheckBox consent = new() { Content = "I reviewed the text and optional image. Send this report.", Margin = new Thickness(0, 12, 0, 8) };
    private readonly Button submit = Ui.Button("Send report"), prepare = Ui.Button("Preview exactly what will be sent");
    private readonly Image image = new() { MaxHeight = 220, Stretch = System.Windows.Media.Stretch.Uniform };
    private readonly TextBlock status = Ui.Text("");
    private readonly PrivacyScrubber scrubber = new();
    private byte[]? png;
    private FrozenReport? frozen;
    private bool busy;
    private readonly StackPanel screenshotActions = new() { Orientation = Orientation.Horizontal };
    private readonly CancellationTokenSource cancel = new();
    public ReporterWindow(ReporterHostOptions options)
    {
        this.options = options; Ui.Configure(this, "Kotor Academy · Bug Report");
        var content = new StackPanel { Margin = new Thickness(20) };
        Content = new ScrollViewer { Content = content, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        Brand.Apply(this, "Bug Report", 260);
        content.Children.Add(Ui.Text("Nothing is sent until you preview and click Send report. Text removes local usernames, Steam IDs, paths and IP addresses. Check the preview for any other personal details."));
        void Field(string label, Control control) { content.Children.Add(Ui.Text(label)); System.Windows.Automation.AutomationProperties.SetName(control, label); content.Children.Add(control); }
        Field("Short title", title); Field("Category", category); Field("Description", description); Field("Steps to reproduce", steps);
        var images = screenshotActions;
        var attach = Ui.Button("Choose screenshot…"); var remove = Ui.Button("Remove screenshot");
        attach.Click += (_, _) => {
            try {
                var dialog = new OpenFileDialog { Filter = "Images|*.png;*.jpg;*.jpeg", Multiselect = false };
                if (dialog.ShowDialog(this) != true) return;
                png = Screenshot.Sanitize(dialog.FileName); image.Source = Screenshot.Image(png); Invalidate();
            } catch (Exception e) when (Ui.Expected(e)) { status.Text = scrubber.Scrub(e.Message); }
        };
        remove.Click += (_, _) => { png = null; image.Source = null; Invalidate(); };
        images.Children.Add(attach); images.Children.Add(remove); content.Children.Add(images);
        content.Children.Add(Ui.Text("Optional image: only the displayed PNG pixels are included. Check for names, chats and other private information in the image; text scrubbing cannot remove them."));
        content.Children.Add(image);
        prepare.Click += (_, _) => Prepare(); content.Children.Add(prepare);
        var tabs = new TabControl { Height = 270 };
        foreach (var pair in new[] { ("Issue text", preview), ("Exact JSON / relay payload", wire), ("Destination / browser URL", destination) })
        {
            pair.Item2.IsReadOnly = true;
            tabs.Items.Add(new TabItem { Header = pair.Item1, Content = pair.Item2 });
        }
        content.Children.Add(tabs); content.Children.Add(consent); content.Children.Add(submit); content.Children.Add(status);
        submit.IsEnabled = false; consent.IsEnabled = false;
        foreach (var box in new[] { title, description, steps }) box.TextChanged += (_, _) => Invalidate();
        category.SelectionChanged += (_, _) => Invalidate();
        consent.Checked += (_, _) => submit.IsEnabled = frozen != null && !busy;
        consent.Unchecked += (_, _) => submit.IsEnabled = false;
        submit.Click += async (_, _) => await Send();
        Closed += (_, _) => { cancel.Cancel(); cancel.Dispose(); };
        Closing += (_, e) => { if (busy) { cancel.Cancel(); e.Cancel = true; status.Text = "Cancelling… wait for completion before closing."; } };
    }
    private void Invalidate()
    {
        frozen = null; consent.IsChecked = false; consent.IsEnabled = false; submit.IsEnabled = false;
        preview.Clear(); wire.Clear(); destination.Clear(); status.Text = "Preview required after changes.";
    }
    private void Prepare()
    {
        if (busy) return;
        try
        {
            var context = ContextCollector.Collect(options.Collection, options.Session, Hardware.Collect(), scrubber);
            frozen = ReportFactory.Freeze(new(title.Text, (string)category.SelectedItem, description.Text, steps.Text), context, scrubber, png);
            preview.Text = frozen.Markdown;
            wire.Text = options.Delivery.Mode == DeliveryMode.Relay
                ? JsonSerializer.Serialize(RelayClient.Payload(frozen), new JsonSerializerOptions { WriteIndented = true }) : frozen.Json;
            destination.Text = options.Delivery.Mode == DeliveryMode.Relay
                ? "HTTPS POST " + options.Delivery.RequireRelay() + "\n\nGitHub App creates an issue in " + IssueUrl.Repository +
                    ". Screenshot, if selected, is stored in that repository's configured attachment branch."
                : IssueUrl.Build(frozen) + "\n\nThe browser sends the URL above. A new local folder contains kja-report.zip: report.md, context.json, and optional screenshot.png. Attach it yourself in GitHub. A private repository requires your existing repository access.";
            consent.IsChecked = false; consent.IsEnabled = true; status.Text = "Review all tabs and the image, then confirm.";
        }
        catch (Exception e) when (Ui.Expected(e)) { Invalidate(); status.Text = scrubber.Scrub(e.Message); }
    }
    private async Task Send()
    {
        if (busy || frozen == null || consent.IsChecked != true) return;
        var report = frozen; busy = true; submit.IsEnabled = prepare.IsEnabled = consent.IsEnabled = false;
        screenshotActions.IsEnabled = false;
        title.IsEnabled = description.IsEnabled = steps.IsEnabled = category.IsEnabled = false;
        try
        {
            string bundle = BundleWriter.Write(report, options.BundleRoot);
            if (options.Delivery.Mode == DeliveryMode.Browser)
            {
                Ui.Open(bundle); Ui.Open(IssueUrl.Build(report));
                status.Text = "Browser and bundle folder opened. Attach kja-report.zip, review the GitHub form and click Submit new issue there. No issue has been submitted by this app.";
            }
            else
            {
                using var http = Ui.Http();
                Uri issue = await RelayClient.SendAsync(http, options.Delivery, report, cancel.Token);
                status.Text = "Created issue: " + issue + "\nLocal bundle retained. Copy this link to view the issue.";
            }
            frozen = null; consent.IsChecked = false;
        }
        catch (Exception e) when (Ui.Expected(e)) { status.Text = scrubber.Scrub(e.Message); }
        finally
        {
            busy = false; prepare.IsEnabled = true;
            screenshotActions.IsEnabled = true;
            title.IsEnabled = description.IsEnabled = steps.IsEnabled = category.IsEnabled = true;
            // Each attempt consumes consent, including timeout/failure (server may have accepted it).
            frozen = null; consent.IsChecked = false; consent.IsEnabled = false;
        }
    }
}
