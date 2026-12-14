# Theming and Media Guide

`upkit` ships 45 built-in themes and full `.colortheme` file support alongside inline image, audio, and video widgets.

## Themes and `.colortheme` Palettes

Load any custom `.colortheme` file (`key = #RRGGBB` or JSON) using `ThemeRegistry.loadColorThemeFile(path)`, or export an existing palette with `ThemeRegistry.exportColorTheme(id)`. Verify rendered styles with `designAuditCss` so drop shadows and emojis never enter the UI.

## Clipboard Media and Lightbox Zoom

Classify clipboard or local files with `platformClipboardFromDataUri` and `platformClipboardFromFile`, then render them using `uiImageView`, `uiAudioPlayer`, `uiVideoPlayer`, and `uiMediaLightbox` (25% to 400% zoom).
