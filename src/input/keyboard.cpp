#include "input/keyboard.h"

#include <windows.h>

namespace hollow::input {

void sendChord(const std::vector<Key>& keys) {
    if (keys.empty()) return;
    std::vector<INPUT> in;
    in.reserve(keys.size() * 2);
    auto add = [&](const Key& k, bool up) {
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = static_cast<WORD>(k.vk);
        i.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(k.vk), MAPVK_VK_TO_VSC));
        i.ki.dwFlags = (k.extended ? KEYEVENTF_EXTENDEDKEY : 0) | (up ? KEYEVENTF_KEYUP : 0);
        in.push_back(i);
    };
    for (const auto& k : keys) add(k, false);
    for (auto it = keys.rbegin(); it != keys.rend(); ++it) add(*it, true);
    SendInput(static_cast<UINT>(in.size()), in.data(), sizeof(INPUT));
}

}  // namespace hollow::input
