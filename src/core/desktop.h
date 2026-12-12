#pragma once
#include <algorithm>
#include <vector>

namespace hollow {

struct Rect {
    int x = 0, y = 0, w = 1920, h = 1080;  // pixels in virtual-desktop coordinates
};

constexpr int kMonitorAll = -1;  // config "all": the whole virtual desktop

inline Rect boundingRect(const std::vector<Rect>& rs) {
    if (rs.empty()) return {};
    int x0 = rs[0].x, y0 = rs[0].y, x1 = rs[0].x + rs[0].w, y1 = rs[0].y + rs[0].h;
    for (const auto& r : rs) {
        x0 = (std::min)(x0, r.x); y0 = (std::min)(y0, r.y);
        x1 = (std::max)(x1, r.x + r.w); y1 = (std::max)(y1, r.y + r.h);
    }
    return {x0, y0, x1 - x0, y1 - y0};
}

// monitors[0] must be the primary monitor. sel: 1 = primary, 2.. = the others, kMonitorAll = everything.
// An index that does not exist (monitor unplugged) falls back to the primary monitor.
inline Rect pickMonitor(int sel, const std::vector<Rect>& monitors, Rect fallback = {}) {
    if (monitors.empty()) return fallback;
    if (sel == kMonitorAll) return boundingRect(monitors);
    if (sel >= 1 && size_t(sel - 1) < monitors.size()) return monitors[size_t(sel - 1)];
    return monitors[0];
}

// Virtual-desktop pixel -> 0..65535 absolute mouse coordinate (MOUSEEVENTF_VIRTUALDESK).
inline long absoluteCoord(int pixel, int origin, int size) {
    if (size <= 1) return 0;
    const long long v = (long long)(pixel - origin) * 65535LL / (size - 1);
    return (long)std::clamp(v, 0LL, 65535LL);
}

}  // namespace hollow
