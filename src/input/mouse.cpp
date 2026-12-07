#include "input/mouse.h"

#include <windows.h>

namespace hollow::input {

static void send(DWORD flags, DWORD data = 0, LONG dx = 0, LONG dy = 0) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.mouseData = data;
    in.mi.dwFlags = flags;
    SendInput(1, &in, sizeof(INPUT));
}

void moveAbs(int x, int y) {
    const int w = GetSystemMetrics(SM_CXSCREEN);
    const int h = GetSystemMetrics(SM_CYSCREEN);
    const LONG nx = static_cast<LONG>(x * 65535LL / (w - 1));
    const LONG ny = static_cast<LONG>(y * 65535LL / (h - 1));
    send(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, 0, nx, ny);
}

void buttonDown(Button b) {
    send(b == Button::Left ? MOUSEEVENTF_LEFTDOWN
         : b == Button::Right ? MOUSEEVENTF_RIGHTDOWN
                              : MOUSEEVENTF_MIDDLEDOWN);
}

void buttonUp(Button b) {
    send(b == Button::Left ? MOUSEEVENTF_LEFTUP
         : b == Button::Right ? MOUSEEVENTF_RIGHTUP
                              : MOUSEEVENTF_MIDDLEUP);
}

void scroll(int delta) { send(MOUSEEVENTF_WHEEL, static_cast<DWORD>(delta)); }

}  // namespace hollow::input
