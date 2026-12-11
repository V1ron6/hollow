#pragma once
#include <optional>
#include <string>

namespace hollow::gesture {

// Static hand poses, defined by which of index/middle/ring/pinky are extended (thumb ignored).
// bit0 = index, bit1 = middle, bit2 = ring, bit3 = pinky.
enum class Pose { None, Fist, Two, Three, Horns };

inline const char* poseName(Pose p) {
    switch (p) {
        case Pose::Fist: return "fist";
        case Pose::Two: return "two";
        case Pose::Three: return "three";
        case Pose::Horns: return "horns";
        default: return "none";
    }
}

inline std::optional<Pose> poseFromName(const std::string& n) {
    if (n == "fist") return Pose::Fist;
    if (n == "two") return Pose::Two;
    if (n == "three") return Pose::Three;
    if (n == "horns") return Pose::Horns;
    return std::nullopt;
}

// mask < 0 means "some finger is between curled and extended": not a definite pose.
inline Pose poseFromMask(int mask) {
    switch (mask) {
        case 0b0000: return Pose::Fist;
        case 0b0011: return Pose::Two;    // index + middle
        case 0b0111: return Pose::Three;  // index + middle + ring
        case 0b1001: return Pose::Horns;  // index + pinky
        default: return Pose::None;       // includes the flat open hand (0b1111) and pointing (0b0001)
    }
}

inline constexpr int kPoseCount = 5;

}  // namespace hollow::gesture
