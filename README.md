<img src=".github/assets/header.png" alt="Kapture" width="269">

[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![AUR](https://img.shields.io/aur/version/kapture)](https://aur.archlinux.org/packages/kapture)

**Kapture** takes fast screenshots and screen recordings on KDE Plasma 6 (Wayland) without any
loading time. You pick a window or drag a region, draw on it or record it, and copy or save it.
The controls are really easy to use and are always visible to you.

### Screenshot

![Taking a screenshot: drag a region, draw on it, copy it](.github/assets/kapture-screenshot.webp)

### Recording

![Recording a window: pick it, choose format and frame rate, record, save](.github/assets/kapture-recording.webp)

### Settings

![Settings](.github/assets/kapture-settings.png)

## Requirements

- KDE Plasma 6 on Wayland (KWin). X11 and other desktops are not supported: Kapture relies on
  KWin's screenshot and screencast interfaces.
- Qt 6.6+, KDE Frameworks 6 (KGlobalAccel, KNotifications, KI18n 6.21+, Kirigami), Kirigami Addons,
  qqc2-desktop-style, layer-shell-qt, KWayland, KPipeWire, plasma-wayland-protocols.
- PipeWire with WirePlumber, and its command-line tools (`pw-dump`, `pw-metadata`; on Debian
  and Ubuntu in `pipewire-bin`) for choosing a microphone.
- Developed and tested on Arch Linux. Hardware video encoding uses VAAPI when a driver is
  installed (Mesa for AMD, `intel-media-driver` for Intel); otherwise the CPU encodes.
- The interface is translatable (KI18n, translation domain `kapture`); no translations are shipped yet.

## Usage

Press the screenshot key: every monitor freezes in about 50 ms and you get a crosshair.

- **Click** a window to select exactly its bounds; **drag** to select a region (across monitors too).
  Outside the selection is darkened.
- After releasing: a region gets handles to resize and can be moved; a window selection is locked.
  Arrow keys move the selection by a pixel, Shift+arrows resize it, right click starts over.
- The toolbar sits outside the selection (below, above, right, left — the first that fits on the
  selection's own monitor), otherwise inside it; never on another monitor, never in the image or
  the recording. The drawing tools sit in their own box; the active tool adds its colours and thickness there.
- **Esc** or **Enter** copies the selection to the clipboard and closes at once.
  **Ctrl+S** opens the save dialog (in the screenshot folder), **Ctrl+Q** closes without copying,
  double-click copies too. ⚙ opens Settings; the frozen screenshot steps aside
  while the window is open and comes back unchanged when you close it.
- Drawing: pen (P), arrow (A), rectangle (R), text (T), pixelate (X), with colour and thickness;
  undo/redo with Ctrl+Z / Ctrl+Shift+Z. Hover a button to see its shortcut.

### Recording

**Record** (Ctrl+R) unfreezes the desktop. The selection stays as a frame, everything else
clicks through and the keyboard stays with your game or app. Until you start, a region can still be
resized by its handles and moved by the round knob beside it; a window selection follows its window.
The outline and handles use the system accent colour; Settings → General → Appearance picks another.
A window is captured without its title bar and borders (Settings → General → Windows). KWin's
window stream always includes them, so such a window is recorded as the region of its contents:
the recording keeps the window's position from when it starts.

- Start/stop: **Meta+Shift+R** (or Meta+R), pause/resume: **Meta+Shift+P**, also in fullscreen games.
- The recording bar has three boxes: format (MP4 / WebM / GIF / WebP), frame rate, system sound,
  microphone and settings (hidden while recording); start/stop, pause and the time; close.
- The microphone is the system default input unless another one is chosen in Settings → Recording;
  Kapture then moves its own input stream to that device (WirePlumber `target.object`), so the
  system default is left alone.
- Stop opens the save dialog immediately: the video is encoded live on the GPU (VAAPI) into a
  hidden file next to its destination, so it is finished the moment you stop (measured: 2 ms) and
  saving is just a rename. Closing the dialog keeps the frame for another take; the unsaved clip
  stays in `~/.cache/kapture/unsaved-recording.*` until the next one.
- The trash button (while recording) throws the take away without asking and goes back to Start, with the
  same frame, format and settings, ready for the next take.
- The close button ends it (a running recording is stopped and offered for saving first).

### Global shortcuts

These are the keys Spectacle uses by default. If Spectacle is installed, Plasma gives the keys to
it: remove Spectacle's shortcuts in System Settings → Keyboard → Shortcuts → Spectacle (or
uninstall it), and Kapture gets them.

| Key | Action |
|---|---|
| Print, Meta+Shift+S, Meta+Shift+Print | Region or window |
| Shift+Print | The monitor under the cursor |
| Meta+Print | The active window |
| Meta+Ctrl+Print | The window under the cursor |
| Meta+Shift+R, Meta+R | Start/stop recording (opens the selection if nothing is open) |
| Meta+Shift+P | Pause/resume recording |

Change them in System Settings → Keyboard → Shortcuts → Kapture. Settings: `kapture --settings`
or ⚙ in the toolbar. One window with pages for General, Screenshots, Recording, Shortcuts and
About; every change applies at once and is stored in `~/.config/kapture/kapture.conf`.

## Build & install

Arch Linux, from the AUR:

```bash
paru -S kapture   # or yay, or any AUR helper
```

Arch Linux, from this checkout:

```bash
cd dist && makepkg -si
kapture --daemon &   # or log out and in: it autostarts with Plasma
```

Other distributions:

```bash
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build
```

For development, `cmake -B build -G Ninja && ninja -C build`. KWin only lets a program take
screenshots and screencasts if a desktop file with its exact `Exec` path grants it, so point a
`~/.local/share/applications/de.labystudio.kapture.desktop` at the build (remove it again before
installing the package, it would shadow the system one).

## Releasing

Raise the version in `CMakeLists.txt` (`project(kapture VERSION x.y.z)`) and push to `master`.
The Release workflow then tags `vx.y.z`, publishes a GitHub release with the source tarball and
the Arch package, and pushes the PKGBUILD to the AUR. It can also be started by hand (Actions →
Release → Run workflow). Every push and pull request runs the Build workflow, which builds the
AUR package in an Arch Linux container.

- `aur/PKGBUILD.template` is the AUR package; `dist/PKGBUILD` builds from a checkout. Both must
  list the same dependencies (the build checks this).
- The AUR push needs the repository secret `AUR_SSH_PRIVATE_KEY`: the private SSH key of an AUR
  account that maintains the `kapture` package.

## Design notes

- C++20 / Qt 6 / QML, one small resident process (`kapture --daemon`, autostarted). It owns the
  global shortcuts (KGlobalAccel) and a D-Bus service `de.labystudio.kapture`; running `kapture`
  again (launcher, `--fullscreen`, `--record`, …) just forwards to it. Idle it only waits: 0 CPU.
- **Freeze**: KWin's `org.kde.KWin.ScreenShot2.CaptureScreen` for every monitor in parallel, native
  resolution, raw pixels through a pipe read on worker threads (~25 ms for two monitors).
- **Overlay**: one layer-shell surface per monitor (layer-shell-qt, overlay layer, above fullscreen
  games), created at startup and reused with persistent scene graphs; the frozen image is uploaded
  once as a texture and drawn 1:1. First frame ~45–60 ms after the key.
- **Windows**: KWin's plasma window management protocol (KWayland) gives frame geometry, stacking
  order and desktops, event-driven; used for click-to-pick and to follow a window while recording.
- **Recording**: KWin's screencast protocol (`zkde_screencast_unstable_v1`, `stream_region` /
  `stream_window`) into KPipeWire's `PipeWireRecord`, which encodes with VAAPI and records system
  sound / microphone. While not frozen, the overlay's input region is only the toolbar (and the
  border while adjustable) and it takes no keyboard.
- **Not in the recording**: a tiny KWin script marks Kapture's own windows `excludeFromCapture`.
- **Desktop file**: `X-KDE-DBUS-Restricted-Interfaces=org.kde.KWin.ScreenShot2` and
  `X-KDE-Wayland-Interfaces=org_kde_plasma_window_management,zkde_screencast_unstable_v1` grant the
  permissions; the app ID `de.labystudio.kapture` matches the file name.
- Debug: run `QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES='kapture*.info=true;kapture*.debug=true' kapture --daemon`;
  it logs capture and first-frame times.
- Over D-Bus, `ToggleRecording` opens the selection and stops a recording but never starts one:
  starting takes the user's own shortcut or click, so other programs cannot record the screen
  through Kapture.
  For scripted UI tests, configure with `-DKAPTURE_TEST_HOOKS=ON`: that adds `Test*` D-Bus methods
  (select, pick, draw, record, save) and test environment variables. Never ship such a build: the
  methods let any program take screenshots through Kapture without the user doing anything.

## License

MIT, see [LICENSE](LICENSE).
