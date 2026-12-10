#pragma once
#include <array>

namespace hollow {

// x,y normalized to the (mirrored) camera frame [0,1]; z relative to the wrist, in frame-width units.
struct Landmark { float x, y, z; };
using Hand = std::array<Landmark, 21>;

// MediaPipe hand landmark indices.
namespace lm {
constexpr int Wrist = 0;
constexpr int ThumbTip = 4;
constexpr int IndexMcp = 5, IndexTip = 8;
constexpr int MiddleMcp = 9, MiddleTip = 12;
constexpr int RingMcp = 13, RingTip = 16;
constexpr int PinkyMcp = 17, PinkyTip = 20;
}  // namespace lm

}  // namespace hollow
