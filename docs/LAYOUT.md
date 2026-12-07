# Project layout

```
hollow/
├── .github/
│   └── workflows/
│       └── build.yml         CI: Windows build, artifact, tag release
├── assets/
│   └── logo.svg              Project logo
├── config/
│   └── gestures.json         Gesture -> action mapping (stage 3 consumes it)
├── docs/
│   └── LAYOUT.md             This file
├── models/                   ONNX hand models (not bundled)
├── src/
│   ├── main.cpp              Entry point, main loop
│   ├── capture/
│   │   └── camera.h          Webcam capture (OpenCV)
│   ├── vision/
│   │   └── hand_tracker.h    Palm detect + 21 landmarks (ONNX Runtime)
│   ├── gesture/
│   │   └── one_euro.h        One-Euro smoothing filter
│   └── input/
│       ├── mouse.h           Mouse injection interface
│       └── mouse.cpp         Win32 SendInput implementation
├── CHANGELOG.md
├── CMakeLists.txt
├── PROGRESS.md
└── README.md
```

## Data flow

```
Camera -> HandTracker -> [21 landmarks] -> gesture layer (filter, pinch, poses)
                                                 |
                                                 v
                                        action (config/gestures.json)
                                                 |
                                                 v
                                      input/mouse, keyboard, ShellExecute
```

## Module rules

- `capture` and `vision` know nothing about Windows input.
- `input` knows nothing about vision; it takes screen coordinates and button events.
- `gesture` is the only layer that interprets landmarks.
