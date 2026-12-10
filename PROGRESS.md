# Progress

Last updated: 2026-12-10

## Current stage: 2 (Click/drag) code complete, awaiting first run on Windows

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

## Verification status (honest)

- Verified: unit tests (cursor + gesture) build and pass (Linux, g++); model input/output shapes via Python OpenCV.
- NOT verified: the C++ tracker and app were never compiled or run here (no OpenCV C++ headers, no hand image, no Windows). The first CI run is the compile check; the first run on your PC is the accuracy check. Expect a small fix or two.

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
