#include "input/launch.h"

#include <windows.h>
#include <shellapi.h>

namespace hollow::input {

static std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

bool launch(const std::string& target, const std::string& args) {
    const std::wstring t = widen(target), a = widen(args);
    // Target and arguments stay separate: nothing is concatenated into a shell command line.
    const HINSTANCE r = ShellExecuteW(nullptr, L"open", t.c_str(), a.empty() ? nullptr : a.c_str(), nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(r) > 32;
}

}  // namespace hollow::input
