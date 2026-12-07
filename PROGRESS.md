# Progress

Last updated: 2026-12-07

## Current stage: 0 (Spike), in progress

- [x] Decide platform (Windows only) and language (C++)
- [x] Define stages and exit criteria (README)
- [x] Project layout and build files
- [x] Mouse injection wrapper
- [x] One-Euro filter
- [x] Webcam preview loop
- [x] CI workflow to compile on Windows (first run not yet verified)
- [ ] Obtain palm detection + hand landmark ONNX models
- [ ] ONNX Runtime session (DirectML) in `HandTracker`
- [ ] Palm detect, crop, landmark decode, 21 points
- [ ] Landmark overlay on preview
- [ ] Measure frame time (target under 30 ms)

## Notes

- Nothing here has been compiled or run yet. It was written off-Windows; first task on your machine is a build check.
- Stage 1 will wire fingertip (landmark 8) -> One-Euro -> `Mouse::moveAbs`.

## Log

| Date | Entry |
|---|---|
| 2026-12-07 | Repurposed Hollow, picked C++/Windows, drafted stages, new logo, scaffold + docs |
| 2026-12-07 | Added GitHub Actions build workflow |
