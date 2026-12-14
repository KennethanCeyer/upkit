// benchmarks/apps/avalonia_cs/Program.cs - .NET 8 Avalonia UI (cross-platform WPF/XAML family) benchmark
using System;
using System.Collections.Generic;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Styling;
using Avalonia.Themes.Fluent;
using Avalonia.Threading;

namespace AvaloniaBench;

public class BenchApp : Application
{
    public static int TargetFrames = 1;

    public override void Initialize()
    {
        RequestedThemeVariant = ThemeVariant.Dark;
        Styles.Add(new FluentTheme());
    }

    public override void OnFrameworkInitializationCompleted()
    {
        if (ApplicationLifetime is Avalonia.Controls.ApplicationLifetimes.IClassicDesktopStyleApplicationLifetime desktop)
        {
            var win = new Window
            {
                Title = "Avalonia benchmark",
                Width = 800,
                Height = 520,
                Background = SolidColorBrush.Parse("#111113")
            };

            var grid = new Grid();
            grid.ColumnDefinitions.Add(new ColumnDefinition(220, GridUnitType.Pixel));
            grid.ColumnDefinitions.Add(new ColumnDefinition(1, GridUnitType.Star));

            var docs = new List<string>();
            for (int i = 1; i <= 12; i++) docs.Add($"Document {i:D2}.md");

            var list = new ListBox { ItemsSource = docs, SelectedIndex = 0 };
            Grid.SetColumn(list, 0);
            grid.Children.Add(list);

            var editor = new TextBox
            {
                Text = "Avalonia .NET desktop GUI benchmark payload\n",
                AcceptsReturn = true,
                FontFamily = new FontFamily("monospace"),
                BorderThickness = new Thickness(0)
            };
            Grid.SetColumn(editor, 1);
            grid.Children.Add(editor);

            win.Content = grid;
            desktop.MainWindow = win;

            int rendered = 0;
            void StepFrame()
            {
                rendered++;
                win.InvalidateVisual();
                if (rendered >= TargetFrames)
                {
                    Console.WriteLine($"AVALONIA_CS_BENCH_OK {TargetFrames}");
                    desktop.Shutdown(0);
                }
                else
                {
                    Dispatcher.UIThread.Post(StepFrame, DispatcherPriority.Render);
                }
            }

            win.Opened += (_, _) => Dispatcher.UIThread.Post(StepFrame, DispatcherPriority.Render);
        }
        base.OnFrameworkInitializationCompleted();
    }
}

public static class Program
{
    [STAThread]
    public static void Main(string[] args)
    {
        if (args.Length >= 1 && int.TryParse(args[0], out int n) && n > 0)
        {
            BenchApp.TargetFrames = n;
        }
        AppBuilder.Configure<BenchApp>()
            .UsePlatformDetect()
            .StartWithClassicDesktopLifetime(Array.Empty<string>());
    }
}
