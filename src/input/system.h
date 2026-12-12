#pragma once

#include <vector>

#include "core/desktop.h"

namespace hollow::input {

struct Size { int w, h; };

Size screenSize();          // primary monitor, pixels

// Opt in to per-monitor DPI awareness so pixel coordinates are real pixels on every display.
// Call once at startup, before creating any window.
void enableDpiAwareness();

// Hide the console window (used by --minimized).
void hideConsole();

// Monitor rectangles in virtual-desktop pixels, primary monitor first.
std::vector<Rect> monitors();
bool isKeyDown(int vk);     // global (works when the Hollow window is not focused)

// Give the preview window the app icon (embedded in the exe). False if the window is not found yet.
bool setWindowIcon(const char* title);

constexpr int kKeyF6 = 0x75;  // VK_F6: calibrate
constexpr int kKeyF7 = 0x76;  // VK_F7: reload config
constexpr int kKeyF8 = 0x77;  // VK_F8: toggle control
constexpr int kKeyF9 = 0x78;  // VK_F9: quit
constexpr int kKeyF10 = 0x79;  // VK_F10: settings window

}  // namespace hollow::input
