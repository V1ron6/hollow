#include "input/system.h"

#include <windows.h>

namespace hollow::input {

Size screenSize() { return {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)}; }

void enableDpiAwareness() {
    using SetCtx = BOOL(WINAPI*)(HANDLE);
    if (HMODULE u = GetModuleHandleW(L"user32.dll"))
        if (auto fn = reinterpret_cast<SetCtx>(reinterpret_cast<void*>(GetProcAddress(u, "SetProcessDpiAwarenessContext"))))
            if (fn(reinterpret_cast<HANDLE>(-4))) return;  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    SetProcessDPIAware();  // Windows 8.1 and older fallback
}

static BOOL CALLBACK collect(HMONITOR m, HDC, LPRECT, LPARAM lp) {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(m, &mi)) return TRUE;
    auto* v = reinterpret_cast<std::vector<Rect>*>(lp);
    const Rect r{mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                 mi.rcMonitor.bottom - mi.rcMonitor.top};
    if (mi.dwFlags & MONITORINFOF_PRIMARY) v->insert(v->begin(), r);
    else v->push_back(r);
    return TRUE;
}

std::vector<Rect> monitors() {
    std::vector<Rect> v;
    EnumDisplayMonitors(nullptr, nullptr, collect, reinterpret_cast<LPARAM>(&v));
    return v;
}

void hideConsole() {
    if (HWND c = GetConsoleWindow()) ShowWindow(c, SW_HIDE);
}

bool isKeyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

bool setWindowIcon(const char* title) {
    HWND w = FindWindowA(nullptr, title);
    if (!w) return false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    auto load = [&](int cx, int cy) {
        return static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, cx, cy, 0));
    };
    HICON big = load(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    HICON smallIcon = load(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    if (big) SendMessageW(w, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(big));
    if (smallIcon) SendMessageW(w, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    return big || smallIcon;
}

}  // namespace hollow::input
