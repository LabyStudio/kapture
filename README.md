# Kapture

Fast screenshots and screen recordings for KDE Plasma 6 on Wayland.

Press the screenshot key: every monitor freezes in about 50 ms and you get a crosshair.

- **Click** a window to select exactly its bounds; **drag** to select a region (across monitors too).
  Outside the selection is darkened.
- After releasing: a region gets handles to resize and can be moved; a window selection is locked.
  Arrow keys move the selection by a pixel, Shift+arrows resize it, right click starts over.
- The toolbar sits outside the selection (below, above, right, left — the first that fits on the
  selection's own monitor), otherwise inside it; never on another monitor, never in the image or
  the recording. While a drawing tool is active, its colours and thickness sit in a box beside it.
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
- The close button ends it (a running recording is stopped and offered for saving first).

### Global shortcuts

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

```bash
cd dist && makepkg -f && sudo pacman -U kapture-0.1.0-1-x86_64.pkg.tar.zst
kapture --daemon &   # or log out and in: it autostarts with Plasma
```

For development, `cmake -B build -G Ninja && ninja -C build`. KWin only lets a program take
screenshots and screencasts if a desktop file with its exact `Exec` path grants it, so point a
`~/.local/share/applications/de.labystudio.kapture.desktop` at the build (remove it again before
installing the package, it would shadow the system one).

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
- Debug: run `QT_FORCE_STDERR_LOGGING=1 kapture --daemon`; it logs capture and first-frame times.
  Hidden `Test*` D-Bus methods drive a session from scripts (select, pick, draw, record, save).
