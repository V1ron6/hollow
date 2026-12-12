# Hand tracking: how it works and how it was evaluated

## Pipeline (`src/vision/`)

1. **Palm detection** (BlazePalm, 192x192) finds the hand when it is not being followed.
2. **ROI**: a square around the hand, rotated so the wrist-to-middle-knuckle axis points up, sized from the palm box (3x) or from last frame's landmarks (2x). It is warped to 224x224 in one step with black fill, so the square may extend past the frame border and a partly visible hand keeps its proportions. (`roi.h`, OpenCV-free and unit-tested.)
3. **Landmarks** (21 points) from the hand model, mapped back to frame pixels.
4. **Tracking**: next frame's ROI comes from these landmarks, so palm detection is skipped. If confidence drops below 0.5 the tracker re-detects in the same frame.

The overlay shows `track` or `detect` and the time per frame.

## What changed in v0.3.1 and why

Reported problems: the hand is lost near the frame edges, and fingers get confused under rotation or overlap. The old pipeline (ported from OpenCV Zoo) clipped the crop at the frame border, rotated in a second pass, and ran palm detection on every frame.

## Evaluation (be careful how you read this)

Setup: 35 single-hand 640x480 frames taken from a real webcam demo clip (OpenCV Zoo `mppalmdet_demo.gif`, both hands separated), OpenCV 4.10, Python mirror of the C++ pipeline. "Truth" is the published Zoo pipeline's landmarks on the untouched frame; a result counts as good if its mean landmark error is under 0.25 palm lengths. Transformations (rotation, sliding the hand past the border) were applied to the images afterwards. The C++ ROI geometry matches the Python to ~5e-10.

| Test | Old (Zoo) | New |
|---|---|---|
| Hand 15% outside the frame, per-frame detection | 76% good | 81% |
| Hand 30% outside | 59% | 67% |
| Hand 45% outside | 30% | 38% |
| Hand slides out of frame over 14 frames | 56% good | 65% per-frame, **75% with tracking** |
| Time per frame while tracking (Python, this machine) | 36 ms | 18 ms |
| Hand rotated 0..270 degrees, per-frame | ~91-100% | ~91-100% (a tie) |
| Hand rotating 0->180 continuously | 95% | 93-95% (a tie) |

Palm score threshold 0.5 -> 0.25 and landmark acquisition confidence 0.8 -> 0.7 were chosen on the same frames; with them, 0 of 47 hand-free images produced a false hand (the landmark confidence rejects them).

## Limits, honestly

- Improvements at the frame edge are real but modest; beyond ~45% of the hand outside the frame nothing works well.
- Rotation was already handled by the Zoo pipeline; this change does not improve it. Fingers overlapping each other is a limit of the landmark model, not of the crop. Tracking helps keep identities stable from frame to frame, but does not fix a wrong pose.
- The test set is small (35 samples from one clip with one background and lighting), the images carry some overlay graphics from the demo, and the numbers come from the Python mirror, not the C++ app. Treat them as direction, not as a benchmark.
- If fingers still jump on a real webcam, the next step is light per-landmark smoothing (One-Euro), at the cost of a little pinch latency.
