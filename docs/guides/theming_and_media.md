# Theming and Media Guide

This guide covers switching between `upkit`'s 88 built-in Light and Dark themes, importing and exporting `.colortheme` palettes, validating CSS compliance, and rendering clipboard or local media inline with a zoomable lightbox.

## 1. Switching Built-In Themes

`ThemeRegistry` starts with flat monochrome Light and Dark defaults (`mono-dark`, `mono-light`, `up-minimal-dark`, `up-minimal-light`, `monochrome-ink`, `nord-slate`) alongside 82 well-known developer themes (`brogrammer`, `dracula`, `tokyo-night`, `one-dark`, `catppuccin-mocha`, `solarized-dark`, `gruvbox-dark`, `monokai-pro`, `github-dark`, `nord`, `ayu-dark`, `rose-pine`, `kanagawa`, `everforest`, `night-owl`, `vesper`, `oxocarbon-dark`, `flexoki-dark`, and more).

```up
import ThemeRegistry, themeEmitCssVariables from upkit.theme.tokens

func listAndApplyThemes() {
    reg = ThemeRegistry()
    print("Built-in themes:", len(reg.listIds()))

    dark = reg.get("mono-dark")
    light = reg.get("mono-light")
    print("Dark canvas:", dark.bgCanvas, "Light canvas:", light.bgCanvas)

    cssVars = themeEmitCssVariables(dark)
    print("Emitted CSS custom properties:", len(cssVars), "bytes")
}
```

## 2. Importing and Exporting `.colortheme` and JSON Palettes

Users can customize colors with plain key-value `.colortheme` files or JSON payloads. Call `loadColorThemeFile` to read from disk, `loadColorThemeContent` to parse an in-memory string, or `exportColorTheme` to save any registered theme back to `.colortheme` format.

```ini
# custom.colortheme
id = slate-day
name = Slate Day
mode = light
bgCanvas = #FFFFFF
bgSubtle = #F5F5F6
textPrimary = #111113
textSecondary = #5E5E66
termBg = #FFFFFF
termFg = #111113
ansi0 = #111113
ansi1 = #B91C1C
ansi2 = #15803D
```

```up
import ThemeRegistry, designAuditCss, themeEmitCssVariables from upkit.theme.tokens

func manageCustomThemes() {
    reg = ThemeRegistry()

    loadedId = reg.loadColorThemeFile("./themes/custom.colortheme")
    if loadedId != "" {
        print("Loaded custom theme:", reg.get(loadedId).name)
    }

    exported = reg.exportColorTheme("brogrammer")
    print("Exported brogrammer bytes:", len(exported))

    jsonTheme = reg.loadFromJson("{\"id\":\"paper\",\"name\":\"Paper\",\"mode\":\"light\",\"bgCanvas\":\"#FAFAFA\"}")
    if isSome(jsonTheme) {
        css = themeEmitCssVariables(expect(jsonTheme, "paper"))
        print("Audit issues:", len(designAuditCss(css)))
    }
}
```

## 3. Clipboard Media and Inline Lightbox Zoom

`upkit` detects image, audio, video, text, and file payloads from either data URIs or local file paths. Pair `platformClipboardFromDataUri` and `platformClipboardFromFile` with `uiImageView`, `uiAudioPlayer`, `uiVideoPlayer`, and `uiMediaLightbox` (supporting 25% to 400% zoom) to render rich media directly inside your views.

```up
import ClipboardKind, platformClipboardFromFile, platformClipboardFromDataUri from upkit.platform.platform
import uiColumn, uiImageView, uiAudioPlayer, uiVideoPlayer, uiMediaLightbox from upkit.widgets.widgets

func buildMediaFeed(dataUri: str, zoomPct: int) -> UiNode {
    clip = platformClipboardFromDataUri(dataUri, "capture.png")
    feed = uiColumn("mediaFeed", 12)

    if clip.kind == ClipboardKind.Image {
        feed.addChild(uiImageView("previewImg", dataUri, clip.fileName, 420, 240, "lightbox:open"))
        feed.addChild(uiMediaLightbox("lightbox", true, "image", dataUri, clip.fileName, zoomPct, "lightbox:close"))
    } else if clip.kind == ClipboardKind.Audio {
        feed.addChild(uiAudioPlayer("audioClip", dataUri, clip.fileName, 12, clip.mimeType))
    } else if clip.kind == ClipboardKind.Video {
        feed.addChild(uiVideoPlayer("videoClip", dataUri, clip.fileName, "", clip.mimeType, "lightbox:open"))
    }
    return feed
}
```

When you are ready to connect your UI to native OS shells, embedded JavaScript plugins, and automated E2E tests, continue to the [Native Host and Testing Guide](./native_and_testing.md).
