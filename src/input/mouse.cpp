#include "input/mouse.h"

#include <windows.h>

#include "core/desktop.h"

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
    // Coordinates are virtual-desktop pixels (can be negative with a monitor left of / above the primary).
    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    send(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK, 0,
         static_cast<LONG>(absoluteCoord(x, vx, vw)), static_cast<LONG>(absoluteCoord(y, vy, vh)));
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
