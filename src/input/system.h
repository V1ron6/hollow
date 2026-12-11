#pragma once

namespace hollow::input {

struct Size { int w, h; };

Size screenSize();          // primary monitor, pixels
bool isKeyDown(int vk);     // global (works when the Hollow window is not focused)

constexpr int kKeyF7 = 0x76;  // VK_F7: reload config
constexpr int kKeyF8 = 0x77;  // VK_F8: toggle control
constexpr int kKeyF9 = 0x78;  // VK_F9: quit

}  // namespace hollow::input
