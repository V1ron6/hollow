#pragma once
#include <string>
#include <vector>

#include "gesture/cursor_mapper.h"
#include "gesture/pinch.h"
#include "gesture/poses.h"
#include "input/keymap.h"

namespace hollow::settings {

enum class Direction { Left, Right, Up, Down };
const char* directionName(Direction d);

struct PoseSettings {
    double extendedMin = 1.5;
    double curledMax = 1.25;
    int frames = 3;  // consecutive frames to enter or leave a pose
};

struct ScrollSettings {
    bool enabled = true;
    gesture::Pose pose = gesture::Pose::Two;
    double gain = 600;       // wheel units per palm length of vertical hand travel (120 = one notch)
    bool invert = false;     // false: hand down scrolls down
    double deadzone = 0.004; // palm lengths per frame ignored as jitter
};

struct SwipeSettings {
    double minDistance = 1.0;  // palm lengths
    double maxTime = 0.4;      // seconds window
    double minSpeed = 3.0;     // palm lengths per second
    double dominance = 1.5;    // main axis must beat the other axis by this factor
    double cooldown = 0.8;     // seconds blocked after a swipe (also blocks the return stroke)
};

// pose + swipe direction -> key chord
struct Binding {
    gesture::Pose pose;
    Direction dir;
    std::vector<input::Key> keys;
    std::string label;  // e.g. "ctrl+win+left"
};

struct Settings {
    gesture::CursorConfig cursor;
    gesture::ClickConfig click;
    PoseSettings poses;
    ScrollSettings scroll;
    SwipeSettings swipe;
    std::vector<Binding> bindings;
    std::vector<std::string> warnings;  // unknown keys etc. (non-fatal)
};

// Built-in defaults (same as the shipped config/gestures.json).
Settings defaults();

// Parse JSON text on top of the defaults. On failure returns false and sets err (out untouched).
bool parse(const std::string& jsonText, Settings& out, std::string& err);
bool loadFile(const std::string& path, Settings& out, std::string& err);

}  // namespace hollow::settings
