#pragma once
#include <optional>
#include <string>

namespace hollow::gesture {

// Static hand poses, defined by which of index/middle/ring/pinky are extended (thumb ignored).
// Pinky, three_low and ring_pinky are meant for app launching (held still, see settings launch).
// bit0 = index, bit1 = middle, bit2 = ring, bit3 = pinky.
enum class Pose { None, Fist, Two, Three, Horns, Pinky, ThreeLow, RingPinky };

inline const char* poseName(Pose p) {
    switch (p) {
        case Pose::Fist: return "fist";
        case Pose::Two: return "two";
        case Pose::Three: return "three";
        case Pose::Horns: return "horns";
        case Pose::Pinky: return "pinky";
        case Pose::ThreeLow: return "three_low";
        case Pose::RingPinky: return "ring_pinky";
        default: return "none";
    }
}

inline std::optional<Pose> poseFromName(const std::string& n) {
    if (n == "fist") return Pose::Fist;
    if (n == "two") return Pose::Two;
    if (n == "three") return Pose::Three;
    if (n == "horns") return Pose::Horns;
    if (n == "pinky") return Pose::Pinky;
    if (n == "three_low") return Pose::ThreeLow;
    if (n == "ring_pinky") return Pose::RingPinky;
    return std::nullopt;
}

// mask < 0 means "some finger is between curled and extended": not a definite pose.
inline Pose poseFromMask(int mask) {
    switch (mask) {
        case 0b0000: return Pose::Fist;
        case 0b0011: return Pose::Two;    // index + middle
        case 0b0111: return Pose::Three;  // index + middle + ring
        case 0b1001: return Pose::Horns;  // index + pinky
        case 0b1000: return Pose::Pinky;  // pinky alone
        case 0b1110: return Pose::ThreeLow;   // middle + ring + pinky
        case 0b1100: return Pose::RingPinky;  // ring + pinky
        default: return Pose::None;       // includes the flat open hand (0b1111) and pointing (0b0001)
    }
}

inline constexpr int kPoseCount = 8;

}  // namespace hollow::gesture
