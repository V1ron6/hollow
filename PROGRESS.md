# Progress

Last updated: 2026-12-12

## Current stage: 3 (Gesture engine) code complete, awaiting first run on Windows

CI build #2 (stage 2) passed on windows-latest: the app compiles with MSVC. Stage 3 CI result pending.

### Stage 0 - Spike
- [x] Decide platform (Windows only) and language (C++)
- [x] Project layout, CMake, CI
- [x] Models obtained and shape-checked with OpenCV DNN (palm 192x192, hand 224x224)
- [x] `HandTracker`: anchors (generated, matches the zoo's table), palm decode, rotate/crop, landmark decode
- [x] Landmark overlay + timings in preview
- [ ] Verify on a real webcam: stable landmarks, under 30 ms/frame

### Stage 1 - Cursor
- [x] Active-region mapping + One-Euro smoothing (`CursorMapper`)
- [x] Unit tests (mapping, jitter reduction, fast tracking, reset) - passing on Linux
- [x] Safety: starts paused, F8 toggle, F9 quit, smoothing reset after hand loss
- [ ] Tune `minCutoff` / `beta` / active region by feel
- [ ] Verify "no visible jitter" on a real run

### Stage 2 - Click/drag
- [x] Pinch ratio normalized by palm size and frame aspect
- [x] `ClickController`: hysteresis, debounce, left/right exclusivity, clutch, lost-hand release
- [x] Fist clutch with debounce; cursor smoothing reset on clutch exit
- [x] Unit tests - passing on Linux
- [ ] Tune thresholds on a real hand (pinch 0.28/0.42, fist 1.25)
- [ ] Verify drag and drop of a file in Explorer

### Stage 3 - Gesture engine
- [x] Pose recognition from finger mask (two / three / horns / fist), debounced, ambiguity rejected
- [x] Scroll (two fingers + vertical motion), swipe with distance/speed/dominance checks + cooldown
- [x] JSON config v2 with validation, warnings, F7 reload that keeps old settings on error
- [x] Key chord sender and key-name table
- [x] Unit tests (engine, settings) - passing on Linux, mutation-checked
- [ ] Tune pose thresholds, scroll gain and swipe speed on a real hand
- [ ] Verify the shortcuts on Windows (virtual desktops, Task View, Alt+Tab)

### Stage 4 - Apps
- [x] Three launch poses (pinky, middle+ring+pinky, ring+pinky), dwell + cooldown + once per hold
- [x] `launch` config section, validation, shipped defaults match built-in defaults (tested)
- [x] ShellExecute launcher (target and args kept separate, UTF-8 safe)
- [x] App icon from the logo, embedded in the exe and set on the preview window
- [x] Unit tests - passing on Linux, mutation-checked
- [ ] CI: confirm the Windows build compiles `launch.cpp`, `system.cpp` and `app.rc` (not compiled locally)
- [ ] Verify on a real hand that the three poses are easy to hold and not triggered by accident; tune `dwell_sec`
- [ ] Check the icon shows on the exe, taskbar and preview window

### Stage 5 - Polish
- [x] Per-monitor DPI awareness, multi-monitor cursor (virtual desktop, negative coordinates, fallback to primary)
- [x] Calibration (two-corner, stillness-based) with per-user file in %APPDATA%
- [x] Tray icon with menu, preview hide/show, `--minimized`, `--no-tray`
- [x] Inno Setup installer + CI release on every successful build (tags = release, main = pre-release)
- [x] Unit tests for geometry, calibration, calibration file, monitor setting
- [ ] CI: confirm the Windows build compiles `tray.cpp`, new `system.cpp`/`mouse.cpp` code and the new `main.cpp` (not compiled locally)
- [ ] CI: confirm the installer step and the release job work (needs the repo's Actions to have write permission for releases)
- [ ] On a real PC: tray menu, F6 calibration feel, second monitor, 125%/150% scaling, start-at-sign-in

### Cursor stability (v0.6.2, reported: unstable, moves to places not pointed at)
- [x] Jump guard + acquire delay, steady zone, tracker size-consistency check, GUI controls; tested on Linux, mutation-checked
- [ ] Not reproduced here (no camera): the real cause is unconfirmed. Needs your feedback: does it still happen, in `track` or `detect`, with what background/lighting
- [ ] If it persists: record a short video of the overlay (or the ms / track-detect readout) so the cause can be pinned down

### Settings window (v0.6.0)
- [x] Win32 window: Cursor / Clicking / Gestures / Shortcuts / Apps tabs, sliders, dropdowns, lists, add/edit dialogs, file picker, restore defaults
- [x] Per-user config in %APPDATA% (priority over shipped file), save + apply without restart
- [x] Portable parts tested: toJson round trip, validate, chord parsing, saveFile
- [x] Windows sources (settings window, tray, input) cross-compiled with MinGW headers; main.cpp checked against stub OpenCV headers
- [ ] Not seen on screen yet: layout, tab look, list widths. Needs a real run and screenshots from you
- [ ] CI: MSVC build (stricter than the checks above), manifest merge for visual styles

### Tracking robustness (v0.3.1, reported: hand lost near edges, fingers confused on rotation/overlap)
- [x] ROI warp with black fill past the border, landmark-based tracking, tuned thresholds
- [x] Evaluated old vs new on real webcam-style frames (see docs/TRACKING.md): +5 to +8 points at the edges, 56% -> 75% when sliding out of frame, ~2x faster; rotation unchanged
- [ ] Confirm on your webcam that edge loss improved; if fingers still jump, add per-landmark smoothing

## Verification status (honest)

- Verified: all unit tests (cursor, gesture, engine, settings) pass on Linux; the Windows app compiled in CI as of stage 2 (build #2). Model shapes checked via Python OpenCV.
- Verified (Python mirror, not the C++ app): tracker accuracy old vs new on 35 real frames, see docs/TRACKING.md.
- NOT verified: the C++ tracker rewrite compiles (only CI will say) and anything on a real hand or webcam (accuracy, ms/frame, thresholds), the Win32 input paths at runtime, and the stage 3 Windows compile (main.cpp and keyboard.cpp are only built on Windows).

## Likely tuning once running

- If inference is over budget: skip palm detection while tracking (derive the next crop from last landmarks), or lower camera resolution; DirectML only if still needed.
- If the cursor feels laggy: raise `beta`; jittery at rest: lower `minCutoff`.

## Log

| Date | Entry |
|---|---|
| 2026-12-07 | Repurposed Hollow, picked C++/Windows, drafted stages, new logo, scaffold + docs |
| 2026-12-07 | Added GitHub Actions build workflow |
| 2026-12-09 | Stage 0 tracker (C++/OpenCV DNN) + Stage 1 cursor, tests, bundled models, CI tests job |
| 2026-12-10 | Stage 2: pinch click/drag, right click, fist clutch, safety releases, gesture tests |
| 2026-12-11 | Stage 3: pose engine, scroll, swipes, JSON config + F7 reload, key chords, tests |
| 2026-12-12 | Tracker v0.3.1: ROI warp past borders, frame-to-frame tracking, tuned thresholds, evaluation |
| 2026-12-12 | Stage 4: pose-to-app launch, launch config, app icon from the logo |
| 2026-12-12 | Stage 5: tray, calibration, multi-monitor + DPI, installer, release on every build |
| 2026-12-12 | v0.5.1: media keys, repeat and run bindings, volume swipes |
| 2026-12-12 | v0.6.0: settings window (F10 / tray), per-user config in %APPDATA% |
| 2026-12-12 | v0.6.1: MSVC build fixes from the repo (small macro, min/max), NOMINMAX |
| 2026-12-13 | v0.6.2: cursor stability (jump guard, steady zone, tracker size check) |
| 2026-12-20 | v0.6.3: hold cursor around clicks, palm-centre anchor, retuned smoothing, fps readout, `--trace` log |
