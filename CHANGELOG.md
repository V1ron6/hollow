# Changelog

Format: newest first. Versions follow stages until 1.0.

## [Unreleased]

### Added
- GitHub Actions workflow: Windows x64 Release build (MSVC + OpenCV via vcpkg), artifact upload, release on `v*` tags

## [0.0.1] - 2026-12-07

### Added
- Repository scaffold: CMake project, `src/` module layout, `config/gestures.json`, `models/`, `docs/`
- New logo (`assets/logo.svg`): open ring with a fingertip dot
- `input/mouse`: Win32 `SendInput` wrapper (move, button down/up, scroll)
- `gesture/one_euro.h`: One-Euro filter for cursor smoothing
- `capture/camera.h` (OpenCV) and `vision/hand_tracker.h` (interface only)
- Webcam preview loop in `main.cpp`

### Changed
- Project repurposed from an Android/Windows security engine to Windows-only hand-gesture PC control
- Language decision: C++ (native Win32 input, ONNX Runtime + DirectML)
