<img src=".github/assets/header.png" alt="Kapture" width="269">

[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![AUR](https://img.shields.io/aur/version/kapture)](https://aur.archlinux.org/packages/kapture)

**Kapture** takes fast screenshots and screen recordings on KDE Plasma 6 (Wayland) without any
loading time. You pick a window or drag a region, draw on it or record it, and copy or save it.
The controls are really easy to use and are always visible to you.

## Features

- **Instant**: press Print and the screen freezes at once
- **Select**: click a window or drag a region, across monitors too
- **Draw**: pen, arrow, rectangle, text and pixelate
- **Copy or save**: Enter copies to the clipboard, Ctrl+S saves
- **Record**: the same selection as MP4, WebM, GIF or WebP, with sound and microphone
- **No waiting**: MP4 and WebM are encoded on the GPU while you record, so they are ready when you stop (GIF and WebP take a moment to convert)
- **Out of the way**: the toolbar never ends up in your screenshot or recording

### Screenshot

![Taking a screenshot: drag a region, draw on it, copy it](.github/assets/kapture-screenshot.webp)

### Recording

![Recording a window: pick it, choose format and frame rate, record, save](.github/assets/kapture-recording.webp)

## Shortcuts

| Key | Action |
|---|---|
| Print | Screenshot of a region or window |
| Meta+Shift+R | Start/stop recording |
| Meta+Shift+P | Pause/resume recording |

Spectacle uses the same keys. If it is installed, remove its shortcuts in System Settings →
Keyboard → Shortcuts → Spectacle. All keys can be changed there under Kapture.

## Requirements

- KDE Plasma 6 on Wayland
- PipeWire
- FFmpeg (for GIF and WebP recordings)

## Install

Arch Linux, from the AUR:

```bash
paru -S kapture   # or yay, or any AUR helper
```

Arch Linux, from this checkout:

```bash
cd dist && makepkg -si
```

Other distributions (development headers of Qt 6, KDE Frameworks 6 and KPipeWire needed):

```bash
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build
```

Kapture starts with Plasma. To start it right away: `kapture --daemon &`

## License

MIT, see [LICENSE](LICENSE).
