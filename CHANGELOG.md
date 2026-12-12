# Changelog

Format: newest first. Versions follow stages until 1.0.

## [Unreleased]

## [0.3.1] - 2026-12-12

### Changed
- Tracker: the hand crop is now one rotated square warped straight to the model input and allowed to extend past the frame border (black fill), instead of a crop clipped to the frame and rotated in a second pass
- Tracker: follows the hand from frame to frame (next crop from last landmarks) and re-detects only when confidence drops; about 2x faster while tracking
- Palm score threshold 0.5 -> 0.25 and landmark acquisition confidence 0.8 -> 0.7 (verified: 0 false hands on 47 hand-free images); tracking keeps going down to 0.5
- Landmarks can now fall slightly outside 0..1 when the hand is partly out of view
- Overlay shows `track` / `detect`; F8 resets the tracker

### Added
- `vision/roi.h`: OpenCV-free ROI geometry; `tests/test_roi.cpp` (rotation sign, crop matrix, palm and landmark ROIs, rotation invariance, validity), mutation-checked
- `docs/TRACKING.md`: method, evaluation numbers and their limits

## [0.3.0] - 2026-12-11

### Added
- Stage 3: `gesture/engine.h` - debounced pose recognition (fist, two, three, horns), scroll, swipe detection with cooldown
- Scroll: hold two fingers up and move the hand up/down (wheel units per palm length, invert and deadzone configurable)
- Swipes: three fingers (desktops left/right, Task View up, show desktop down) and horns (Alt+Tab / Alt+Shift+Tab)
- Config: `settings/` loads and validates `config/gestures.json` (v2), reports precise errors, warns on unknown keys; **F7** hot-reloads, a bad edit keeps the old settings
- `input/keyboard` (SendInput key chords) and `input/keymap.h` (key names -> virtual keys)
- Vendored nlohmann/json 3.11.3 (MIT) in `third_party/`
- Tests: `test_engine` (poses, scroll, swipes, cooldown), `test_settings` (parsing, validation, shipped config matches defaults); mutation-checked that they fail when the logic is broken

### Changed
- The fist clutch is now part of the engine (any held pose freezes the cursor and blocks new clicks)
- Only definite poses count: a finger between curled and extended makes the frame "no pose"
- CMake: `hollow_logic` library shared by the app and all tests; tests are `test_*` executables
- `config/gestures.json` is now the real config (v2), loaded at startup

## [0.2.0] - 2026-12-10

### Added
- Stage 2: left click/drag (thumb+index pinch), right click (thumb+middle pinch), fist clutch
- `gesture/pinch.h` (`ClickController`, `Debounce`): palm-normalized pinch ratio, hysteresis (press < 0.28, release > 0.42), 2-frame debounce, one button at a time, clutch blocks new presses
- `gesture/hand_features.h`: aspect-correct pinch ratio and fist detection
- `core/hand.h`: shared `Hand`/`Landmark` types and landmark indices (keeps gesture code free of OpenCV)
- Safety: release held buttons on F8 off, quit, camera loss, and when the hand is lost for 0.25 s
- `tests/test_gesture.cpp` (hysteresis, blips, exclusivity, clutch, lost-hand release, release-all)
- Overlay: pinch ratios, LEFT/RIGHT/CLUTCH state, pinch line turns green when pressed

### Changed
- Cursor now follows the index knuckle (landmark 5) instead of the fingertip so a click does not move the cursor; set `CursorConfig::landmark = 8` to follow the tip
- Fist is now the clutch (was planned as scroll); scroll moves to a two-finger pose in stage 3
- `config/gestures.json` updated to the compiled values (still reference-only until stage 3)

## [0.1.0] - 2026-12-09

### Added
- Stage 0: `vision/hand_tracker` - MediaPipe palm detection + hand landmarks (21 points) in C++ over OpenCV DNN, ported from opencv_zoo
- Bundled ONNX models in `models/` (Apache-2.0) with provenance and checksums
- Stage 1: `gesture/cursor_mapper` (active-region mapping + One-Euro smoothing), `input/system` (screen size, global hotkeys)
- App: landmark skeleton overlay, per-stage timings, global hotkeys (F8 toggle control, F9 quit); starts paused for safety
- Unit tests (`tests/test_cursor.cpp`) for mapping, smoothing, reset; CTest target
- CI: Linux test job; Windows job now runs tests and ships models and config in the zip

### Changed
- Dropped ONNX Runtime/DirectML in favor of OpenCV DNN (one dependency, simpler CI). Revisit GPU inference if CPU time is too high
- CMake: tests build on any OS, the app only on Windows
- `.gitignore` no longer excludes `*.onnx` (models are bundled)

## [0.0.2] - 2026-12-07

### Added
- GitHub Actions workflow: Windows x64 Release build (MSVC + OpenCV via vcpkg), artifact upload, release on `v*` tags

## [0.0.1] - 2026-12-07

### Added
- Repository scaffold: CMake project, `src/` module layout, `config/gestures.json`, `models/`, `docs/`
- New logo (`assets/logo.svg`): open ring with a fingertip dot
- `input/mouse`: Win32 `SendInput` wrapper (move, button down/up, scroll)
- `gesture/one_euro.h`: One-Euro filter for cursor smoothing
- `capture/camera.h` (OpenCV) and webcam preview loop in `main.cpp`

### Changed
- Project repurposed from an Android/Windows security engine to Windows-only hand-gesture PC control
- Language decision: C++ (native Win32 input)
