# Project layout

```
hollow/
├── .github/
│   └── workflows/
│       └── build.yml             CI: Linux tests, Windows build + tests, tag release
├── assets/
│   ├── logo.svg                  Project logo
│   └── hollow.ico                App icon (from logo.svg, 16-256 px)
├── config/
│   └── gestures.json             Gesture -> action mapping (swipes, launch apps)
├── docs/
│   ├── LAYOUT.md                 This file
│   └── TRACKING.md               Tracker method, evaluation, limits
├── models/
│   ├── README.md                 Provenance, checksums, I/O shapes, licenses
│   ├── palm_detection_mediapipe_2023feb.onnx
│   └── handpose_estimation_mediapipe_2023feb.onnx
├── src/
│   ├── main.cpp                  Entry point, main loop, overlay, hotkeys
│   ├── ui/
│   │   ├── tray.h            Tray icon + menu interface
│   │   ├── tray.cpp          Win32 notification-area icon
│   │   ├── settings_window.h Settings window interface
│   │   └── settings_window.cpp  Win32 settings GUI (tabs, sliders, editors)
│   ├── app.rc                    Windows resources: icon + version info
│   ├── core/
│   │   ├── desktop.h             Monitor selection, virtual-desktop coordinates (no deps)
│   │   └── hand.h                Hand/Landmark types and landmark indices (no deps)
│   ├── capture/
│   │   └── camera.h              Webcam capture (OpenCV, DirectShow)
│   ├── vision/
│   │   ├── roi.h                 ROI geometry (rotation, crop matrix), no OpenCV
│   │   ├── hand_tracker.h        Palm detect + landmarks + frame-to-frame tracking
│   │   └── hand_tracker.cpp      Palm decode (opencv_zoo-derived), ROI warp, landmark model
│   ├── gesture/
│   │   ├── point_guard.h         Cursor teleport protection (no deps)
│   │   ├── anchor_hold.h         Rewind and freeze the cursor around clicks (no deps)
│   │   ├── calibration.h         Two-corner calibration state machine (no deps)
│   │   ├── one_euro.h            One-Euro smoothing filter
│   │   ├── cursor_mapper.h       Landmark -> smoothed screen pixel (no OS deps)
│   │   ├── hand_features.h       Pinch ratio, finger mask, palm center
│   │   ├── poses.h               Pose enum, names, finger-mask mapping
│   │   ├── pinch.h               Debounce + ClickController (left/right/safety)
│   │   └── engine.h              Pose debounce, scroll, swipe detection (no OS deps)
│   ├── settings/
│   │   ├── settings.h            Config structs, defaults
│   │   └── settings.cpp          JSON parse + validation (config v2)
│   └── input/
│       ├── keymap.h              Key names -> virtual keys (no OS deps)
│       ├── keyboard.h / .cpp     Win32 SendInput key chords
│       ├── mouse.h / mouse.cpp   Win32 SendInput mouse
│       ├── launch.h / launch.cpp ShellExecute app launcher
│       └── system.h / system.cpp Screen size, global key state, window icon
├── installer/
│   └── hollow.iss                Inno Setup script (CI builds the installer)
├── tests/
│   ├── test_cursor.cpp           Mapping + smoothing tests (any OS)
│   ├── test_gesture.cpp          Pinch/click/safety tests (any OS)
│   ├── test_guard.cpp            Point guard + cursor deadband (any OS)
│   ├── test_desktop.cpp          Monitors, coordinates, calibration (any OS)
│   ├── test_roi.cpp              ROI geometry (any OS)
│   ├── test_engine.cpp           Poses, scroll, swipes, cooldown (any OS)
│   └── test_settings.cpp         Config parsing + validation (any OS)
├── third_party/
│   └── nlohmann/                 json.hpp 3.11.3 + MIT license
├── CHANGELOG.md
├── index.html                    Project site (root, so GitHub Pages can serve it)
├── CMakeLists.txt
├── PROGRESS.md
└── README.md
```

## Data flow

```
Camera -> HandTracker -> [21 landmarks] -> CursorMapper / ClickController / GestureEngine
                                                 |        (settings from config/gestures.json)
                                                 v
                                  cursor, click events, scroll, swipe bindings
                                                 |
                                                 v
                                  input/mouse, input/keyboard, input/launch
```

## Module rules

- `capture` and `vision` know nothing about Windows input.
- `input` knows nothing about vision; it takes screen coordinates and button events.
- `gesture` is the only layer that interprets landmarks, and stays free of OS and OpenCV so it is unit-testable anywhere.
