# Models

Bundled, unmodified, from [OpenCV Zoo](https://github.com/opencv/opencv_zoo) (MediaPipe models converted to ONNX; Apache-2.0).

| File | Source | Size | SHA-256 |
|---|---|---|---|
| `palm_detection_mediapipe_2023feb.onnx` | `models/palm_detection_mediapipe` | 3,905,734 | `78ff51c38496b7fc8b8ebdb6cc8c1abb02fa6c38427c6848254cdaba57fcce7c` |
| `handpose_estimation_mediapipe_2023feb.onnx` | `models/handpose_estimation_mediapipe` | 4,099,621 | `db0898ae717b76b075d9bf563af315b29562e11f8df5027a1ef07b02bef6d81c` |

I/O (NHWC, RGB, float32 in 0..1), checked with OpenCV DNN:

- Palm: input `1x192x192x3` -> `1x2016x18` (box + 7 palm landmarks per anchor), `1x2016x1` (score logit)
- Hand: input `1x224x224x3` -> `1x63` landmarks (21 x xyz), `1x1` confidence, `1x1` handedness, `1x63` world landmarks

Original MediaPipe models: Apache-2.0, Google. The anchor grid and pre/post-processing in `src/vision/hand_tracker.cpp` follow opencv_zoo's `mp_palmdet.py` and `mp_handpose.py`.
