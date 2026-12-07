<p align="center"><img src="assets/logo.svg" width="128" alt="Hollow logo"></p>

# Hollow

Hand-gesture control for Windows. Move the cursor, click, drag files, switch windows and launch apps with your hand and a webcam.

- **Platform:** Windows only
- **Language:** C++17 (Win32 `SendInput`, OpenCV capture, ONNX Runtime + DirectML for hand landmarks)
- **License:** open source

## Stages

| Stage | Goal | Done when | Status |
|---|---|---|---|
| 0. Spike | Webcam capture + hand landmark inference, landmark overlay | Stable 21 landmarks, under 30 ms/frame | In progress (scaffold done) |
| 1. Cursor | Index fingertip drives the cursor, One-Euro smoothing | Cursor feels usable, no visible jitter | Not started |
| 2. Click/drag | Pinch = left down/up (hysteresis), second pinch = right click, clutch gesture to pause | Drag and drop files works | Not started |
| 3. Gesture engine | State machine, JSON config mapping gesture to action, scroll, swipe, Alt+Tab, virtual desktops | Gestures remappable without recompiling | Not started |
| 4. Apps | Pose to launch app / shortcut | Launch 3 apps by pose reliably | Not started |
| 5. Polish | Tray app, calibration UI, DPI and multi-monitor, installer | Daily-drivable | Not started |

## Docs

- [Project layout](docs/LAYOUT.md)
- [Progress log](PROGRESS.md)
- [Changelog](CHANGELOG.md)

## CI

GitHub Actions (`.github/workflows/build.yml`) builds a Windows x64 Release on every push to `main`, every PR, and on manual run. The zip is attached to the run as an artifact. Pushing a tag like `v0.0.2` also publishes it as a GitHub Release.

## Build (Windows)

Requires: Visual Studio 2022 (MSVC), CMake 3.20+, OpenCV, ONNX Runtime (DirectML build).

```
cmake -B build -DOpenCV_DIR=<path> -Donnxruntime_DIR=<path>
cmake --build build --config Release
build\Release\hollow.exe
```

Hand models (palm detection + hand landmark, ONNX) go in `models/`. They are not bundled yet.
