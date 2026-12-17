# Theming and Media Guide

This guide explains how `upkit` manages Light and Dark color tokens, how to let users load custom `.colortheme` or JSON palettes, and how to display images, audio, and video clips inside your application with a zoomable lightbox viewer.

## 1. Switching Between 88 Built-In Themes

Every visual token in `upkit` (canvas background, elevated surfaces, borders, primary and secondary text, accent buttons, and 16 syntax/status colors) is grouped inside a `ThemeSpec` object managed by `ThemeRegistry`.

By default, `ThemeRegistry` ships 88 ready-to-use themes: flat monochrome defaults (`mono-dark`, `mono-light`, `up-minimal-dark`, `up-minimal-light`, `monochrome-ink`, `nord-slate`) plus 82 popular developer palettes (`brogrammer`, `dracula`, `tokyo-night`, `one-dark`, `catppuccin-mocha`, `solarized-dark`, `gruvbox-dark`, `monokai-pro`, `github-dark`, `nord`, `rose-pine`, `kanagawa`, and more).

```up
import ThemeRegistry, themeEmitCssVariables from upkit.theme.tokens

func inspectThemes() {
    reg = ThemeRegistry()
    print("Total built-in themes:", len(reg.listIds()))

    dark = reg.get("mono-dark")
    light = reg.get("mono-light")
    print("mono-dark  canvas:", dark.bgCanvas, "| text:", dark.textPrimary)
    print("mono-light canvas:", light.bgCanvas, "| text:", light.textPrimary)

    # Generate CSS custom properties (--bg-canvas, --text-primary, etc.) for rendering
    cssVars = themeEmitCssVariables(dark)
    print("CSS variables generated:", len(cssVars), "bytes")
}
```

Expected output:

```text
Total built-in themes: 88
mono-dark  canvas: #0B0B0C | text: #F4F4F5
mono-light canvas: #FFFFFF | text: #111113
CSS variables generated: 1091 bytes
```

### Visual Preview of Built-In Palettes

Here are 6 of the 88 palettes rendered directly from `ThemeRegistry.get(id)` tokens:

<p align="center">
  <img src="../assets/guide_themes_dark.png#gh-dark-mode-only" width="820" alt="6 built-in upkit ThemeRegistry palettes shown on dark canvas" />
  <img src="../assets/guide_themes_light.png#gh-light-mode-only" width="820" alt="6 built-in upkit ThemeRegistry palettes shown on light canvas" />
</p>

## 2. Importing and Exporting Custom `.colortheme` Files

A `.colortheme` file is a plain text key-value file that lets your users share or tweak color schemes without recompiling your app. Here is a minimal Light theme file (`slate-day.colortheme`):

```ini
# slate-day.colortheme
id = slate-day
name = Slate Day
mode = light
bgCanvas = #FFFFFF
bgSubtle = #F5F5F6
textPrimary = #111113
textSecondary = #5E5E66
```

Load it from disk with `loadColorThemeFile`, export any built-in theme to `.colortheme` text with `exportColorTheme`, or load a JSON object with `loadFromJson`. You can also pass emitted CSS to `designAuditCss` to catch accidental drop shadows (`box-shadow`, `drop-shadow`, `text-shadow`) or emoji characters automatically:

```up
import ThemeRegistry, designAuditCss, themeEmitCssVariables from upkit.theme.tokens

func loadAndAuditTheme() {
    reg = ThemeRegistry()

    loadedId = reg.loadColorThemeFile("./themes/slate-day.colortheme")
    if loadedId != "" {
        t = reg.get(loadedId)
        css = themeEmitCssVariables(t)
        issues = designAuditCss(css)
        print("Loaded:", t.name, "| compliance issues:", len(issues))
    }

    # Export any registered theme so users can customize it
    exported = reg.exportColorTheme("nord")
    print("Exported nord.colortheme:", len(exported), "bytes")
}
```

If an invalid file extension or malformed JSON is supplied, `loadColorThemeFile` returns `""` and `loadFromJson` returns `nil` safely without crashing your application.

## 3. Inline Images, Audio, Video, and Zoom Lightbox

When users paste an image from the clipboard or attach a local media file in a notes, chat, or documentation app, `upkit` classifies the media type automatically using `platformClipboardFromDataUri` or `platformClipboardFromFile` and renders it with dedicated flat widgets:

- `uiImageView` displays a bounded image card with a click-to-zoom action.
- `uiMediaLightbox` opens a full-window flat overlay supporting `25%` to `400%` zoom when the user clicks the image.
- `uiAudioPlayer` and `uiVideoPlayer` render inline playback controls with title and duration metadata.

```up
import UiNode from upkit.core.node
import ClipboardKind, platformClipboardFromDataUri from upkit.platform.platform
import uiColumn, uiImageView, uiAudioPlayer, uiVideoPlayer, uiMediaLightbox from upkit.widgets.widgets

func buildMediaPanel(imageUri: str, audioUri: str) -> UiNode {
    panel = uiColumn("mediaPanel", 12)

    imgClip = platformClipboardFromDataUri(imageUri, "layout_preview.svg")
    if imgClip.kind == ClipboardKind.Image {
        panel.addChild(uiImageView("img1", imageUri, imgClip.fileName + " (click to zoom)", 360, 150, "lb:open"))
        panel.addChild(uiMediaLightbox("lb1", false, "image", imageUri, imgClip.fileName, 150, "lb:close"))
    }

    audClip = platformClipboardFromDataUri(audioUri, "voice_note.wav")
    if audClip.kind == ClipboardKind.Audio {
        panel.addChild(uiAudioPlayer("aud1", audioUri, audClip.fileName + " (0:04)", 4, audClip.mimeType))
    }
    return panel
}
```

### Rendered Visual Result

Below is the real output rendered by `upkit` for `uiImageView` (left) and `uiAudioPlayer` (right) in Dark and Light modes:

<p align="center">
  <img src="../assets/guide_media_dark.png#gh-dark-mode-only" width="820" alt="Rendered upkit inline image card and audio player in dark mode" />
  <img src="../assets/guide_media_light.png#gh-light-mode-only" width="820" alt="Rendered upkit inline image card and audio player in light mode" />
</p>

## Next Steps

To package your app into a single native binary, use optional OS shell/scripting modules, or write automated CI tests without a display server, continue to the [Native Host and Testing Guide](./native_and_testing.md).
