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
| 3. Gesture engine | State machine, JSON config mapping gesture to action, scroll, swipe, Alt+Tab, virtual desktops | Gestures remappable without recompiling | Not started |
| 4. Apps | Pose to launch app / shortcut | Launch 3 apps by pose reliably | Not started |
| 5. Polish | Tray app, calibration UI, DPI and multi-monitor, installer | Daily-drivable | Not started |

## Use

1. Run `hollow.exe` (keep the `models/` folder next to it).
2. It starts **paused**. Press **F8** to turn control on or off, from any window.
3. Move your hand inside the grey rectangle; that area maps to the whole screen. The cursor follows your **index knuckle** (the yellow ring), so pinching does not shift it.
4. **Pinch thumb + index** = left button (hold the pinch to drag, release to drop). **Pinch thumb + middle** = right click.
5. **Fist** = clutch: the cursor freezes, like lifting a mouse, so you can reposition your hand.
6. **F9** or **Esc** quits. Buttons are always released on quit, on F8 off, and if the hand is lost for 0.25 s.

The preview shows the landmark skeleton and per-frame time (palm + landmark inference).

## Docs

- [Project layout](docs/LAYOUT.md)
- [Progress log](PROGRESS.md)
- [Changelog](CHANGELOG.md)
- [Models and licenses](models/README.md)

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
