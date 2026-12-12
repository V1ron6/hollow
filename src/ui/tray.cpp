#include "ui/tray.h"

#include <windows.h>
#include <shellapi.h>

namespace hollow::ui {

namespace {
constexpr UINT kTrayMsg = WM_APP + 1;
constexpr UINT kIconId = 1;
enum : UINT { kIdToggle = 1, kIdPreview, kIdCalibrate, kIdReload, kIdSettings, kIdQuit };

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}
}  // namespace

struct Tray::Impl {
    HWND hwnd = nullptr;
    HICON icon = nullptr;
    UINT taskbarCreated = 0;
    bool controlOn = false, previewShown = true, added = false;
    std::vector<Command> pending;

    NOTIFYICONDATAW base() const {
        NOTIFYICONDATAW d{};
        d.cbSize = sizeof(d);
        d.hWnd = hwnd;
        d.uID = kIconId;
        return d;
    }

    void tip(NOTIFYICONDATAW& d) const {
        lstrcpynW(d.szTip, controlOn ? L"Hollow - control ON" : L"Hollow - paused", ARRAYSIZE(d.szTip));
    }

    void add() {
        NOTIFYICONDATAW d = base();
        d.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        d.uCallbackMessage = kTrayMsg;
        d.hIcon = icon;
        tip(d);
        added = Shell_NotifyIconW(NIM_ADD, &d) != FALSE;
    }

    void showMenu() {
        HMENU m = CreatePopupMenu();
        AppendMenuW(m, MF_STRING, kIdSettings, L"Settings...  (F10)");
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING | (controlOn ? MF_CHECKED : 0), kIdToggle, L"Control on  (F8)");
        AppendMenuW(m, MF_STRING | (previewShown ? MF_CHECKED : 0), kIdPreview, L"Show camera preview");
        AppendMenuW(m, MF_STRING, kIdCalibrate, L"Calibrate...  (F6)");
        AppendMenuW(m, MF_STRING, kIdReload, L"Reload config  (F7)");
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING, kIdQuit, L"Quit  (F9)");
        POINT pt;
        GetCursorPos(&pt);
        SetForegroundWindow(hwnd);  // required so the menu closes when you click elsewhere
        const UINT cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
        PostMessageW(hwnd, WM_NULL, 0, 0);
        DestroyMenu(m);
        switch (cmd) {
            case kIdToggle: pending.push_back(Command::Toggle); break;
            case kIdPreview: pending.push_back(Command::TogglePreview); break;
            case kIdCalibrate: pending.push_back(Command::Calibrate); break;
            case kIdReload: pending.push_back(Command::Reload); break;
            case kIdSettings: pending.push_back(Command::Settings); break;
            case kIdQuit: pending.push_back(Command::Quit); break;
            default: break;
        }
    }

    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        auto* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (self) {
            if (msg == kTrayMsg) {
                const UINT ev = LOWORD(lp);
                if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) self->showMenu();
                else if (ev == WM_LBUTTONDBLCLK) self->pending.push_back(Command::Settings);
                return 0;
            }
            if (msg == self->taskbarCreated) {  // Explorer restarted: the icon must be added again
                self->add();
                return 0;
            }
        }
        return DefWindowProcW(h, msg, wp, lp);
    }
};

Tray::Tray() : p_(new Impl) {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = Impl::proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"HollowTrayWindow";
    RegisterClassW(&wc);
    // Hidden top-level window (never shown). Not message-only: those do not receive the
    // "TaskbarCreated" broadcast that tells us Explorer restarted.
    p_->hwnd = CreateWindowExW(0, wc.lpszClassName, L"Hollow", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    if (!p_->hwnd) return;
    SetWindowLongPtrW(p_->hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p_.get()));
    p_->taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    p_->icon = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                             GetSystemMetrics(SM_CYSMICON), 0));
    p_->add();
}

Tray::~Tray() {
    if (p_ && p_->added) {
        NOTIFYICONDATAW d = p_->base();
        Shell_NotifyIconW(NIM_DELETE, &d);
    }
    if (p_ && p_->hwnd) DestroyWindow(p_->hwnd);
}

bool Tray::ok() const { return p_ && p_->added; }

std::vector<Command> Tray::poll() {
    MSG msg;
    while (PeekMessageW(&msg, p_->hwnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    std::vector<Command> out;
    out.swap(p_->pending);
    return out;
}

void Tray::setState(bool controlOn, bool previewShown) {
    p_->controlOn = controlOn;
    p_->previewShown = previewShown;
    if (!p_->added) return;
    NOTIFYICONDATAW d = p_->base();
    d.uFlags = NIF_TIP;
    p_->tip(d);
    Shell_NotifyIconW(NIM_MODIFY, &d);
}

void Tray::notify(const std::string& title, const std::string& text) {
    if (!p_->added) return;
    NOTIFYICONDATAW d = p_->base();
    d.uFlags = NIF_INFO;
    d.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
    lstrcpynW(d.szInfoTitle, widen(title).c_str(), ARRAYSIZE(d.szInfoTitle));
    lstrcpynW(d.szInfo, widen(text).c_str(), ARRAYSIZE(d.szInfo));
    Shell_NotifyIconW(NIM_MODIFY, &d);
}

}  // namespace hollow::ui
