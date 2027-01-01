# Changelog

Format: newest first. Versions follow stages until 1.0.

## [Unreleased]

### Added
- Project site: `index.html` in the repo root (self-contained, no build step), so GitHub Pages can serve it straight from the `main` branch root

## [0.6.3] - 2026-12-20

### Changed (cursor stability)
- **Hold while clicking** (`gesture/anchor_hold.h`, `cursor.hold_clicks`, on by default): when a click is approaching, a pose is changing, or a button is down, the cursor rewinds ~0.12 s and freezes, so the pinch motion no longer drags the pointer off the target. A held button turns into a drag only after the hand moves a real distance
- **Palm-centre anchor** (`cursor.landmark = "palm"`, new default): the cursor follows the centre of the four knuckles instead of one knuckle, which does not shift when fingers curl. Index knuckle / fingertip still selectable
- Smoothing retuned: `min_cutoff` 0.6, `beta` 0.012
- Settings window: new anchor option and "Hold the cursor still" checkbox
- Overlay shows ms, fps, track/detect and HOLD
- `--trace` writes `%APPDATA%\Hollow\trace.csv` (per-frame cursor, guard, hold and pose data) for diagnosing jumps
- Tests: anchor-hold, palm anchor, settings round trip, engine `changing` flag

## [0.6.2] - 2026-12-13

### Fixed (cursor unstable, jumping to places you did not point at)
- **Jump guard** (`gesture/point_guard.h`): a point that moves faster than a real hand (`cursor.max_speed`, default 4 frame heights per second) is held in place until it stays put for 4 frames; a hand that appears or reappears must stay put for 4 frames before it may move the cursor, and until then it cannot click either. Short dropouts (under 0.25 s) keep the lock, so normal tracking has no added delay
- **Steady zone** (`cursor.deadband_px`, default 2 px): hand wobble smaller than this no longer moves the cursor
- Tracker: while following the hand, a result whose palm size changes by more than 2x between frames is rejected and the hand is searched for again, instead of trusting a crop that latched onto something else
- Settings window: new "Steady zone", "Ignore sudden jumps" and "Fastest hand movement allowed" controls on the Cursor tab
- Tests for the guard (acquire, spikes, relock, dropouts, speed scaling with frame time), the deadband, the size check and the new settings (mutation-checked)

## [0.6.1] - 2026-12-12

### Fixed
- Windows (MSVC) build: `small` is a macro in the Windows headers, so the icon variable in `setWindowIcon` is renamed; `std::min` / `std::max` in `core/desktop.h` are parenthesized and `NOMINMAX` is defined for the app. Found by running the CI build (fixed in the repo by Copilot, merged back here)

## [0.6.0] - 2026-12-12

### Added
- **Settings window** (F10, tray menu "Settings...", or double-click the tray icon). No JSON editing needed:
  - Cursor: which screen, what the cursor follows, smoothness and speed sliders, calibrate button
  - Clicking: pinch thresholds, confirm frames, release delay
  - Gestures: scrolling (pose, speed, reverse), swipe length / speed / pause, pose sensitivity
  - Shortcuts: add / edit / remove swipe shortcuts, with a ready-made action list (virtual desktops, screenshot, lock, volume, play/pause...), custom keys, repeat count, or open a program / file / website (with a file picker)
  - Apps: add / edit / remove hold-to-open apps, hold time and wait time
  - Conflicts (a pose used twice, scroll pose reused...) are caught with a plain message before anything is applied; Restore defaults keeps your calibrated area
- Settings are saved per user in `%APPDATA%\Hollow\gestures.json` (takes priority over the file next to the exe, so upgrades never overwrite your choices); applied instantly on Save
- `settings::toJson`, `saveFile`, `validate`, `setChord` (round-trip tested)

### Changed
- Tray double-click opens the settings window (the preview toggle stays in the menu)

## [0.5.1] - 2026-12-12

### Added
- Media and system keys for bindings: `volume_up`, `volume_down`, `mute`, `play_pause`, `next_track`, `prev_track`, `stop_media`, `printscreen`, `capslock`
- Binding `repeat` (1-50): send the chord several times, for a bigger step
- Bindings can open things: `"run"` (+ optional `"args"`) opens a program, file, folder or URL on a swipe, instead of `"keys"`
- Default swipes: horns up / down = volume up / down (5 steps)
- Tests for the new binding forms, key names and their errors

## [0.5.0] - 2026-12-12 (Stage 5: polish)

### Added
- Tray icon (right-click menu: control on/off, show preview, calibrate, reload config, quit; double-click toggles the preview). `--minimized` starts with the preview and console hidden, `--no-tray` disables the icon. Messages show as tray notifications when the preview is hidden
- Calibration (F6 or tray menu): hold your index knuckle still at the top-left, then the bottom-right of the area you find comfortable; it becomes the active region. Saved per user in `%APPDATA%\Hollow\calibration.json`, overrides `cursor.active_region`, survives reinstalls; F6 again cancels
- Multi-monitor: `cursor.monitor` = `"primary"` (default), a monitor number, or `"all"`. Cursor moves use the virtual desktop, so monitors left of / above the primary work. A missing monitor falls back to the primary
- Per-monitor DPI awareness (cursor lands on the right pixel on scaled displays)
- Installer (`installer/hollow.iss`, Inno Setup): per-user install without admin, Start menu entries, optional desktop shortcut and start-at-sign-in (tray only), keeps your edited `gestures.json` on upgrade
- CI builds the installer and **publishes a release on every successful build**: a normal release for `v*` tags, a pre-release `v<version>-build.<run>` for pushes to main. Assets: portable zip and setup exe
- Tests: monitor selection, virtual-desktop coordinates, calibration state machine, calibration file and monitor setting (any OS)

## [0.4.0] - 2026-12-12 (Stage 4: apps)

### Added
- Launch apps by pose: hold `pinky`, `three_low` (middle+ring+pinky) or `ring_pinky` still for `dwell_sec` (default 1.0 s) to open an app, file, folder or URL via ShellExecute. Defaults: Notepad, Calculator, File Explorer
- `launch` section in `config/gestures.json` (dwell, cooldown, apps list) with validation: no fist, no pose already used for scroll or swipes, no duplicates; F7 reloads it
- On-screen hold-to-open progress bar; one launch per hold plus a cooldown (default 2 s); the cursor is frozen while a launch pose is held
- App icon matching the logo: `assets/hollow.ico` (16-256 px) embedded in `hollow.exe` through `src/app.rc` (also Explorer/taskbar version info), and applied to the preview window
- Engine tests for dwell, once-per-hold, cooldown, abort on release, hand loss, no apps; settings tests for the launch section (mutation-checked)

### Changed
- Pose enum has three new poses (pinky, three_low, ring_pinky); ring+pinky is no longer ignored as a natural hand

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
