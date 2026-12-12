#pragma once
#include <cctype>
#include <optional>
#include <string>

namespace hollow::input {

// A Windows virtual-key code plus whether it needs KEYEVENTF_EXTENDEDKEY (arrows, Win, nav keys).
// Kept free of <windows.h> so config parsing and tests run on any OS.
struct Key {
    int vk;
    bool extended;
};

// Case-insensitive name -> key. Names: ctrl shift alt win tab enter esc space backspace delete insert
// left right up down home end pageup pagedown printscreen capslock, f1..f12, a-z, 0-9,
// volume_up volume_down mute play_pause next_track prev_track stop_media.
inline std::optional<Key> keyFromName(std::string n) {
    for (auto& c : n) c = char(std::tolower(static_cast<unsigned char>(c)));

    struct Entry { const char* name; int vk; bool ext; };
    static const Entry table[] = {
        {"ctrl", 0x11, false},   {"control", 0x11, false}, {"shift", 0x10, false},  {"alt", 0x12, false},
        {"win", 0x5B, true},     {"windows", 0x5B, true},  {"tab", 0x09, false},    {"enter", 0x0D, false},
        {"return", 0x0D, false}, {"esc", 0x1B, false},     {"escape", 0x1B, false}, {"space", 0x20, false},
        {"backspace", 0x08, false}, {"delete", 0x2E, true}, {"insert", 0x2D, true}, {"left", 0x25, true},
        {"up", 0x26, true},      {"right", 0x27, true},    {"down", 0x28, true},    {"home", 0x24, true},
        {"end", 0x23, true},     {"pageup", 0x21, true},   {"pagedown", 0x22, true},
        {"printscreen", 0x2C, true}, {"capslock", 0x14, false},
        {"volume_up", 0xAF, false},  {"volume_down", 0xAE, false}, {"mute", 0xAD, false},
        {"play_pause", 0xB3, false}, {"next_track", 0xB0, false},  {"prev_track", 0xB1, false},
        {"stop_media", 0xB2, false},
    };
    for (const auto& e : table)
        if (n == e.name) return Key{e.vk, e.ext};

    if (n.size() == 1) {
        const char c = n[0];
        if (c >= 'a' && c <= 'z') return Key{0x41 + (c - 'a'), false};
        if (c >= '0' && c <= '9') return Key{0x30 + (c - '0'), false};
    }
    if (n.size() >= 2 && n.size() <= 3 && n[0] == 'f') {
        int f = 0;
        for (size_t i = 1; i < n.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(n[i]))) return std::nullopt;
            f = f * 10 + (n[i] - '0');
        }
        if (f >= 1 && f <= 12) return Key{0x70 + (f - 1), false};
    }
    return std::nullopt;
}

}  // namespace hollow::input
