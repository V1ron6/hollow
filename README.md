<p align="center"><img src="assets/logo.svg" width="128" alt="Hollow logo"></p>

# Hollow

Hand-gesture control for Windows. Move the cursor, click, drag files, switch windows and launch apps with your hand and a webcam.

- **Platform:** Windows only
- **Language:** C++17 (OpenCV capture + DNN for the hand models, Win32 `SendInput` for control)
- **License:** open source

## Stages

| Stage | Goal | Done when | Status |
|---|---|---|---|
| 0. Spike | Webcam capture + hand landmark inference, landmark overlay | Stable 21 landmarks, under 30 ms/frame | Code done, needs a run on your machine |
| 1. Cursor | Hand drives the cursor (index knuckle), One-Euro smoothing | Cursor feels usable, no visible jitter | Code done, needs a run on your machine |
| 2. Click/drag | Pinch = left down/up (hysteresis), second pinch = right click, clutch gesture to pause | Drag and drop files works | Code done, needs a run on your machine |
| 3. Gesture engine | Pose state machine, JSON config mapping gestures to actions, scroll, swipe, Alt+Tab, virtual desktops | Gestures remappable without recompiling | Code done, needs a run on your machine |
| 4. Apps | Hold a pose to launch an app, app icon | Launch 3 apps by pose reliably | Code done, needs a run on your machine |
| 5. Polish | Tray app, calibration, DPI and multi-monitor, installer | Daily-drivable | Code done, needs a run on your machine |

## Use

1. Run `hollow.exe` (keep the `models/` folder next to it).
2. It starts **paused**. Press **F8** to turn control on or off, from any window.
3. Move your hand inside the grey rectangle; that area maps to the whole screen. The cursor follows your **index knuckle** (the yellow ring), so pinching does not shift it.
4. **Pinch thumb + index** = left button (hold the pinch to drag, release to drop). **Pinch thumb + middle** = right click.
5. **Fist** = clutch: the cursor freezes, like lifting a mouse, so you can reposition your hand.
6. **Two fingers up** (index + middle, others curled), then move your hand up or down = scroll.
7. **Three fingers up** (index + middle + ring) then a quick swipe: left / right = previous / next virtual desktop, up = Task View, down = show desktop.
8. **Horns** (index + pinky up) then swipe right = Alt+Tab, left = Alt+Shift+Tab, up = volume up, down = volume down.
9. **Open apps:** hold one pose still for 1 second and a bar fills: **pinky only** = Notepad, **middle + ring + pinky** = Calculator, **ring + pinky** = File Explorer. Drop your hand or change pose to cancel. One launch per hold.
10. **F6** (or tray menu) calibrates: hold your index knuckle still at the top-left, then the bottom-right of the area where your hand is comfortable. It is saved and used from then on. F6 again cancels.
11. **Tray icon:** right-click for the menu (settings, preview, calibrate, quit); double-click opens the settings window. Start with `hollow.exe --minimized` to live in the tray only.
12. **F7** reloads `config/gestures.json` without restarting. **F9** or **Esc** quits. Buttons are always released on quit, on F8 off, and if the hand is lost for 0.25 s.

Poses only count when every finger is clearly up or clearly curled, so a relaxed hand never triggers them, and the flat open hand is deliberately not a pose. While a pose is held the cursor freezes and no new clicks start.

The preview shows the landmark skeleton, per-frame time (`track` = following the hand, `detect` = searching), the current pose and live pinch ratios. A hand partly outside the frame keeps being tracked.

## Settings window

Press **F10** (or right-click the tray icon, then **Settings...**; double-clicking the icon also works). Everything is a slider, dropdown or list: which screen the cursor uses, click sensitivity, scrolling, swipe sensitivity, your shortcuts and your apps. Pick shortcuts from a list (next desktop, screenshot, volume, play/pause...) or type keys, and choose apps with a file picker. **Save** applies it right away; your choices are stored in `%APPDATA%\Hollow\gestures.json`, so updates never overwrite them. Advanced users can still edit the JSON, see below.

## If the cursor is unstable

Open Settings (F10), Cursor tab: raise **Steady zone** (try 4-5 px), turn **Ignore sudden jumps** on and lower **Fastest hand movement allowed** if it still flies off, and move **Smoothness** toward "steadier". Good light on your hand and a plain background help most: a busy background (posters, faces) is what makes the hand model latch on to the wrong thing. Keep **Hold the cursor still while clicking** on, and leave the anchor on **Palm**. If it still misbehaves, run `hollow.exe --trace`, reproduce it, and send `%APPDATA%\Hollow\trace.csv`. The overlay shows fps and `track` while it follows your hand and `detect` while it is searching; a lot of `detect` flicker means it keeps losing the hand.

## Install

Download from the [Releases](../../releases) page: `hollow-setup-<version>.exe` (installs for your user, no admin needed, optional start at sign-in) or the portable `hollow-windows-x64.zip`. Every successful build on `main` publishes a pre-release; version tags (`v0.5.0`) publish normal releases.

## Configure (advanced)

The settings window covers all of this; editing the file is optional. Everything above lives in [`config/gestures.json`](config/gestures.json): pinch thresholds, pose sensitivity, scroll speed/direction, swipe speed/distance/cooldown, which monitor the cursor covers (`cursor.monitor`), and the pose + direction -> key chord bindings (for example `{ "pose": "three", "swipe": "up", "keys": ["win", "tab"] }`). A binding can also repeat a chord (`"repeat": 5`) or open something (`"run": "https://example.com"`), and key names include media keys such as `volume_up`, `mute`, `play_pause`, `next_track`. The `launch` section sets the dwell time and which program, file, folder or URL each launch pose opens. Edit it, press **F7**. Mistakes are reported in the console and the previous settings stay active.

## Site

`index.html` in the repo root is the project site. To publish it: repo Settings, Pages, Source = Deploy from a branch, Branch = `main`, folder = `/ (root)`.

## Docs

- [Project layout](docs/LAYOUT.md)
- [Hand tracking: method and evaluation](docs/TRACKING.md)
- [Progress log](PROGRESS.md)
- [Changelog](CHANGELOG.md)
- [Models and licenses](models/README.md)
- Third-party: [nlohmann/json](third_party/nlohmann/LICENSE.MIT) (MIT)

## CI

GitHub Actions (`.github/workflows/build.yml`):

- `tests`: builds and runs the platform-independent unit tests on Linux (fast).
- `windows`: builds a Windows x64 Release (MSVC + OpenCV via vcpkg), runs the tests, uploads `hollow-windows-x64.zip` as an artifact.
- Pushing a tag like `v0.1.0` also publishes that zip as a GitHub Release.

## Build (Windows)

Requires: Visual Studio 2022 (MSVC), CMake 3.20+, OpenCV with the `dnn` module (vcpkg: `vcpkg install opencv4:x64-windows`).

```
cmake -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
build\Release\hollow.exe
```

Tests only (any OS): `cmake -B build && cmake --build build && ctest --test-dir build`.
