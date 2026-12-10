# Project layout

```
hollow/
├── .github/
│   └── workflows/
│       └── build.yml             CI: Linux tests, Windows build + tests, tag release
├── assets/
│   └── logo.svg                  Project logo
├── config/
│   └── gestures.json             Gesture -> action mapping (stage 3 consumes it)
├── docs/
│   └── LAYOUT.md                 This file
├── models/
│   ├── README.md                 Provenance, checksums, I/O shapes, licenses
│   ├── palm_detection_mediapipe_2023feb.onnx
│   └── handpose_estimation_mediapipe_2023feb.onnx
├── src/
│   ├── main.cpp                  Entry point, main loop, overlay, hotkeys
│   ├── core/
│   │   └── hand.h                Hand/Landmark types and landmark indices (no deps)
│   ├── capture/
│   │   └── camera.h              Webcam capture (OpenCV, DirectShow)
│   ├── vision/
│   │   ├── hand_tracker.h        Palm detect + 21 landmarks
│   │   └── hand_tracker.cpp      Port of opencv_zoo mp_palmdet / mp_handpose
│   ├── gesture/
│   │   ├── one_euro.h            One-Euro smoothing filter
│   │   ├── cursor_mapper.h       Landmark -> smoothed screen pixel (no OS deps)
│   │   ├── hand_features.h       Pinch ratio, fist detection
│   │   └── pinch.h               Debounce + ClickController (left/right/clutch/safety)
│   └── input/
│       ├── mouse.h / mouse.cpp   Win32 SendInput mouse
│       └── system.h / system.cpp Screen size, global key state
├── tests/
│   ├── test_cursor.cpp           Mapping + smoothing tests (any OS)
│   └── test_gesture.cpp          Pinch/click/clutch/safety tests (any OS)
├── CHANGELOG.md
├── CMakeLists.txt
├── PROGRESS.md
└── README.md
```

## Data flow

```
Camera -> HandTracker -> [21 landmarks] -> gesture layer (CursorMapper now; pinch/poses next)
                                                 |
                                                 v
                                        action (config/gestures.json, stage 3)
                                                 |
                                                 v
                                      input/mouse, keyboard, ShellExecute
```

## Module rules

- `capture` and `vision` know nothing about Windows input.
- `input` knows nothing about vision; it takes screen coordinates and button events.
- `gesture` is the only layer that interprets landmarks, and stays free of OS and OpenCV so it is unit-testable anywhere.
