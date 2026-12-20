#include "ui/settings_window.h"

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
// Visual styles (modern-looking controls).
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace hollow::ui {

using settings::Binding;
using settings::Direction;
using settings::LaunchApp;
using settings::Settings;
using gesture::Pose;

namespace {

// ---- text helpers ---------------------------------------------------------------------------------
std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}
std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}
std::wstring numText(double v, bool isInt) {
    wchar_t buf[48];
    if (isInt) swprintf(buf, 48, L"%d", int(std::lround(v)));
    else swprintf(buf, 48, L"%.3g", v);
    return buf;
}
std::wstring controlText(HWND c) {
    const int n = GetWindowTextLengthW(c);
    std::wstring s(size_t(n) + 1, L'\0');
    GetWindowTextW(c, s.data(), n + 1);
    s.resize(size_t(n));
    return s;
}
std::wstring trim(const std::wstring& s) {
    const auto a = s.find_first_not_of(L" \t");
    if (a == std::wstring::npos) return {};
    return s.substr(a, s.find_last_not_of(L" \t") - a + 1);
}

HFONT uiFont() {
    static HFONT f = [] {
        NONCLIENTMETRICSW m{};
        m.cbSize = sizeof(m);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(m), &m, 0);
        return CreateFontIndirectW(&m.lfMessageFont);
    }();
    return f;
}

HWND make(HWND parent, const wchar_t* cls, const std::wstring& text, DWORD style, int x, int y, int w, int h, int id = 0,
          DWORD ex = 0) {
    HWND c = CreateWindowExW(ex, cls, text.c_str(), WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
    return c;
}

void addItem(HWND combo, const std::wstring& s) { SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s.c_str())); }

// ---- domain lists -----------------------------------------------------------------------------------
struct PoseChoice { Pose pose; const wchar_t* label; };
const PoseChoice kPoses[] = {
    {Pose::Two, L"Two fingers up (index + middle)"},
    {Pose::Three, L"Three fingers up (index + middle + ring)"},
    {Pose::Horns, L"Horns (index + pinky)"},
    {Pose::Pinky, L"Pinky only"},
    {Pose::ThreeLow, L"Middle + ring + pinky"},
    {Pose::RingPinky, L"Ring + pinky"},
};
constexpr int kPoseCount = int(sizeof(kPoses) / sizeof(kPoses[0]));
int poseIndex(Pose p) {
    for (int i = 0; i < kPoseCount; ++i)
        if (kPoses[i].pose == p) return i;
    return 0;
}
std::wstring poseLabel(Pose p) { return kPoses[poseIndex(p)].label; }

const wchar_t* dirLabel(Direction d) {
    switch (d) {
        case Direction::Left: return L"Swipe left";
        case Direction::Right: return L"Swipe right";
        case Direction::Up: return L"Swipe up";
        default: return L"Swipe down";
    }
}

struct Preset { const wchar_t* label; const char* keys; int repeat; };
const Preset kPresets[] = {
    {L"Next virtual desktop", "ctrl+win+right", 1}, {L"Previous virtual desktop", "ctrl+win+left", 1},
    {L"Task view (all windows)", "win+tab", 1},     {L"Show desktop", "win+d", 1},
    {L"Switch to next window", "alt+tab", 1},       {L"Switch to previous window", "alt+shift+tab", 1},
    {L"Screenshot (snipping)", "win+shift+s", 1},   {L"Lock the PC", "win+l", 1},
    {L"Close window", "alt+f4", 1},                 {L"Copy", "ctrl+c", 1},
    {L"Paste", "ctrl+v", 1},                        {L"Undo", "ctrl+z", 1},
    {L"Volume up", "volume_up", 5},                 {L"Volume down", "volume_down", 5},
    {L"Mute", "mute", 1},                           {L"Play / pause", "play_pause", 1},
    {L"Next track", "next_track", 1},               {L"Previous track", "prev_track", 1},
};
constexpr int kPresetCount = int(sizeof(kPresets) / sizeof(kPresets[0]));

// ---- generic modal form (used to add / edit a shortcut or an app) ---------------------------------
struct FormField {
    std::wstring label;
    std::vector<std::wstring> options;  // non-empty: a dropdown
    std::wstring text;                  // edit text
    int sel = 0;                        // dropdown selection
    bool browse = false;                // edit with a "..." file picker
};

struct FormState {
    HWND hwnd = nullptr;
    std::vector<FormField>* fields = nullptr;
    std::vector<HWND> ctl;
    bool ok = false, done = false;
    std::function<void(int, FormState&)> onChange;
    std::function<std::wstring(std::vector<FormField>&)> check;  // returns an error text, or empty if fine
};

void readForm(FormState& st) {
    for (size_t i = 0; i < st.fields->size(); ++i) {
        auto& f = (*st.fields)[i];
        if (!f.options.empty()) f.sel = int(SendMessageW(st.ctl[i], CB_GETCURSEL, 0, 0));
        else f.text = controlText(st.ctl[i]);
    }
}

LRESULT CALLBACK formProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* st = reinterpret_cast<FormState*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (!st) return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDOK) {
                readForm(*st);
                if (st->check) {
                    const std::wstring err = st->check(*st->fields);
                    if (!err.empty()) { MessageBoxW(h, err.c_str(), L"Hollow", MB_ICONWARNING | MB_OK); return 0; }
                }
                st->ok = st->done = true;
            } else if (id == IDCANCEL) {
                st->done = true;
            } else if (id >= 200 && id < 300) {  // browse
                const size_t i = size_t(id - 200);
                wchar_t path[MAX_PATH] = {};
                OPENFILENAMEW ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = h;
                ofn.lpstrFile = path;
                ofn.nMaxFile = MAX_PATH;
                ofn.lpstrFilter = L"Programs and files\0*.*\0";
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetOpenFileNameW(&ofn)) SetWindowTextW(st->ctl[i], path);
            } else if (id >= 100 && id < 200 && code == CBN_SELCHANGE && st->onChange) {
                readForm(*st);
                st->onChange(id - 100, *st);
            }
            return 0;
        }
        case WM_CLOSE: st->done = true; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

bool runForm(HWND parent, const wchar_t* title, std::vector<FormField>& fields, std::function<void(int, FormState&)> onChange,
             std::function<std::wstring(std::vector<FormField>&)> check) {
    static bool registered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = formProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"HollowForm";
        RegisterClassW(&wc);
        registered = true;
    }
    FormState st;
    st.fields = &fields;
    st.onChange = std::move(onChange);
    st.check = std::move(check);
    const int rowH = 32, w = 520, h = 20 + int(fields.size()) * rowH + 60;
    RECT r{0, 0, w, h};
    AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU, FALSE);
    RECT pr{};
    GetWindowRect(parent, &pr);
    st.hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"HollowForm", title, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                              pr.left + 40, pr.top + 60, r.right - r.left, r.bottom - r.top, parent, nullptr, inst, nullptr);
    SetWindowLongPtrW(st.hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&st));
    int y = 14;
    for (size_t i = 0; i < fields.size(); ++i, y += rowH) {
        auto& f = fields[i];
        make(st.hwnd, L"STATIC", f.label, SS_LEFT, 12, y + 3, 128, 20);
        if (!f.options.empty()) {
            HWND c = make(st.hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 144, y, 360, 300, int(100 + i));
            for (const auto& o : f.options) addItem(c, o);
            SendMessageW(c, CB_SETCURSEL, f.sel, 0);
            st.ctl.push_back(c);
        } else {
            const int ew = f.browse ? 326 : 360;
            HWND c = make(st.hwnd, L"EDIT", f.text, ES_AUTOHSCROLL | WS_TABSTOP, 144, y, ew, 22, int(100 + i), WS_EX_CLIENTEDGE);
            st.ctl.push_back(c);
            if (f.browse) make(st.hwnd, L"BUTTON", L"...", BS_PUSHBUTTON | WS_TABSTOP, 474, y, 30, 22, int(200 + i));
        }
    }
    make(st.hwnd, L"BUTTON", L"OK", BS_DEFPUSHBUTTON | WS_TABSTOP, w - 190, y + 6, 85, 26, IDOK);
    make(st.hwnd, L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_TABSTOP, w - 95, y + 6, 85, 26, IDCANCEL);

    EnableWindow(parent, FALSE);
    ShowWindow(st.hwnd, SW_SHOW);
    if (!st.ctl.empty()) SetFocus(st.ctl[0]);
    MSG m;
    while (!st.done && GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(st.hwnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    EnableWindow(parent, TRUE);
    DestroyWindow(st.hwnd);
    SetForegroundWindow(parent);
    return st.ok;
}

// ---- page container: forwards control notifications to the main window ----------------------------
LRESULT CALLBACK pageProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND:
        case WM_HSCROLL:
        case WM_NOTIFY:
            return SendMessageW(GetParent(h), msg, wp, lp);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    }
    return DefWindowProcW(h, msg, wp, lp);
}

enum Id {
    kSave = 1001, kClose, kDefaults, kCalibrate,
    kBindAdd = 2001, kBindEdit, kBindRemove, kBindReset,
    kAppAdd = 3001, kAppEdit, kAppRemove,
    kMonitor = 4001, kLandmark, kScrollPose, kScrollOn, kInvert, kJump, kHold, kList1 = 5001, kList2,
};

}  // namespace

// ---------------------------------------------------------------------------------------------------
struct SettingsWindow::Impl {
    struct Row {
        HWND slider = nullptr, value = nullptr;
        double lo = 0, hi = 1;
        bool isInt = false;
        std::function<double(const Settings&)> get;
        std::function<void(Settings&, double)> set;
    };

    HWND hwnd = nullptr, tab = nullptr;
    HWND pages[5] = {};
    HWND monitorCombo = nullptr, landmarkCombo = nullptr, scrollPose = nullptr, scrollOn = nullptr, invert = nullptr,
         jump = nullptr, hold = nullptr;
    HWND bindList = nullptr, appList = nullptr;
    std::vector<Row> rows;
    Settings ws;
    int monitorCount = 1;
    std::optional<Settings> saved;
    bool calibrate = false;

    // -- building --
    void addSlider(HWND page, int y, const wchar_t* label, double lo, double hi, bool isInt, const wchar_t* hint,
                   std::function<double(const Settings&)> get, std::function<void(Settings&, double)> set) {
        make(page, L"STATIC", label, SS_LEFT, 14, y, 300, 18);
        if (hint && *hint) make(page, L"STATIC", hint, SS_RIGHT, 220, y, 232, 18);
        Row r;
        r.slider = make(page, L"msctls_trackbar32", L"", TBS_HORZ | TBS_NOTICKS | WS_TABSTOP, 10, y + 18, 400, 28);
        SendMessageW(r.slider, TBM_SETRANGE, TRUE, MAKELONG(0, 1000));
        r.value = make(page, L"STATIC", L"", SS_LEFT, 420, y + 22, 90, 18);
        r.lo = lo; r.hi = hi; r.isInt = isInt;
        r.get = std::move(get); r.set = std::move(set);
        rows.push_back(std::move(r));
    }

    HWND makeList(HWND page, int id, int x, int y, int w, int h, const wchar_t* c1, const wchar_t* c2, const wchar_t* c3) {
        HWND l = make(page, WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP, x, y, w, h, id,
                      WS_EX_CLIENTEDGE);
        SendMessageW(l, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);
        const wchar_t* names[3] = {c1, c2, c3};
        const int widths[3] = {w * 28 / 100, w * 18 / 100, w * 50 / 100 - 8};
        for (int i = 0; i < 3; ++i) {
            LVCOLUMNW col{};
            col.mask = LVCF_TEXT | LVCF_WIDTH;
            col.pszText = const_cast<wchar_t*>(names[i]);
            col.cx = widths[i];
            SendMessageW(l, LVM_INSERTCOLUMNW, size_t(i), reinterpret_cast<LPARAM>(&col));
        }
        return l;
    }

    void setCell(HWND l, int row, int col, const std::wstring& s) {
        LVITEMW it{};
        it.iSubItem = col;
        it.pszText = const_cast<wchar_t*>(s.c_str());
        SendMessageW(l, LVM_SETITEMTEXTW, size_t(row), reinterpret_cast<LPARAM>(&it));
    }

    void build() {
        HINSTANCE inst = GetModuleHandleW(nullptr);
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES};
        InitCommonControlsEx(&icc);

        static bool registered = false;
        if (!registered) {
            WNDCLASSW wc{};
            wc.lpfnWndProc = mainProc;
            wc.hInstance = inst;
            wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
            wc.lpszClassName = L"HollowSettings";
            wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
            RegisterClassW(&wc);
            WNDCLASSW pc{};
            pc.lpfnWndProc = pageProc;
            pc.hInstance = inst;
            pc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            pc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
            pc.lpszClassName = L"HollowPage";
            RegisterClassW(&pc);
            registered = true;
        }
        RECT r{0, 0, 580, 540};
        AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
        hwnd = CreateWindowExW(0, L"HollowSettings", L"Hollow settings", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                               CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

        tab = make(hwnd, WC_TABCONTROLW, L"", WS_CLIPSIBLINGS | WS_TABSTOP, 10, 10, 560, 470);
        const wchar_t* names[5] = {L"Cursor", L"Clicking", L"Gestures", L"Shortcuts", L"Apps"};
        for (int i = 0; i < 5; ++i) {
            TCITEMW ti{};
            ti.mask = TCIF_TEXT;
            ti.pszText = const_cast<wchar_t*>(names[i]);
            SendMessageW(tab, TCM_INSERTITEMW, size_t(i), reinterpret_cast<LPARAM>(&ti));
        }
        RECT area{};
        GetClientRect(tab, &area);
        SendMessageW(tab, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&area));
        MapWindowPoints(tab, hwnd, reinterpret_cast<POINT*>(&area), 2);
        for (int i = 0; i < 5; ++i)
            pages[i] = CreateWindowExW(0, L"HollowPage", L"", WS_CHILD | WS_CLIPSIBLINGS, area.left, area.top, area.right - area.left,
                                       area.bottom - area.top, hwnd, nullptr, inst, nullptr);

        buildCursorPage(pages[0]);
        buildClickPage(pages[1]);
        buildGesturePage(pages[2]);
        buildShortcutPage(pages[3]);
        buildAppsPage(pages[4]);

        make(hwnd, L"BUTTON", L"Restore defaults", BS_PUSHBUTTON | WS_TABSTOP, 10, 494, 130, 30, kDefaults);
        make(hwnd, L"BUTTON", L"Save", BS_DEFPUSHBUTTON | WS_TABSTOP, 380, 494, 90, 30, kSave);
        make(hwnd, L"BUTTON", L"Close", BS_PUSHBUTTON | WS_TABSTOP, 480, 494, 90, 30, kClose);
        showPage(0);
    }

    void buildCursorPage(HWND p) {
        make(p, L"STATIC", L"Screen the cursor controls", SS_LEFT, 14, 16, 200, 18);
        monitorCombo = make(p, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 220, 12, 290, 200, kMonitor);
        make(p, L"STATIC", L"Cursor follows", SS_LEFT, 14, 52, 200, 18);
        landmarkCombo = make(p, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 220, 48, 290, 100, kLandmark);
        addItem(landmarkCombo, L"Palm (steadiest, recommended)");
        addItem(landmarkCombo, L"Index knuckle");
        addItem(landmarkCombo, L"Index fingertip");
        addSlider(p, 92, L"Smoothness", 0.1, 5, false, L"left = steadier cursor, right = snappier",
                  [](const Settings& s) { return s.cursor.minCutoff; }, [](Settings& s, double v) { s.cursor.minCutoff = v; });
        addSlider(p, 148, L"Speed boost", 0, 0.2, false, L"how quickly fast moves catch up",
                  [](const Settings& s) { return s.cursor.beta; }, [](Settings& s, double v) { s.cursor.beta = v; });
        addSlider(p, 204, L"Steady zone (pixels)", 0, 10, false, L"hand wobble smaller than this is ignored",
                  [](const Settings& s) { return s.cursor.deadbandPx; }, [](Settings& s, double v) { s.cursor.deadbandPx = v; });
        jump = make(p, L"BUTTON", L"Ignore sudden jumps (recommended if the cursor flies away)", BS_AUTOCHECKBOX | WS_TABSTOP, 14, 264, 500, 20, kJump);
        hold = make(p, L"BUTTON", L"Hold the cursor still while clicking or changing pose", BS_AUTOCHECKBOX | WS_TABSTOP, 14, 288, 500, 20, kHold);
        addSlider(p, 314, L"Fastest hand movement allowed", 1, 10, false, L"lower = stricter",
                  [](const Settings& s) { return s.cursor.maxSpeed; }, [](Settings& s, double v) { s.cursor.maxSpeed = v; });
        make(p, L"BUTTON", L"Calibrate comfortable area...", BS_PUSHBUTTON | WS_TABSTOP, 14, 376, 220, 30, kCalibrate);
    }

    void buildClickPage(HWND p) {
        addSlider(p, 12, L"Pinch to press (tighter = harder to click by accident)", 0.1, 0.6, false, L"",
                  [](const Settings& s) { return s.click.downBelow; }, [](Settings& s, double v) { s.click.downBelow = v; });
        addSlider(p, 70, L"Open to release (must be wider than the press)", 0.2, 0.9, false, L"",
                  [](const Settings& s) { return s.click.upAbove; }, [](Settings& s, double v) { s.click.upAbove = v; });
        addSlider(p, 128, L"Frames to confirm a click", 1, 6, true, L"lower = faster, higher = fewer false clicks",
                  [](const Settings& s) { return double(s.click.downFrames); },
                  [](Settings& s, double v) { s.click.downFrames = s.click.upFrames = int(std::lround(v)); });
        addSlider(p, 186, L"Release buttons when the hand is lost (seconds)", 0.1, 2, false, L"",
                  [](const Settings& s) { return s.click.lostReleaseSec; }, [](Settings& s, double v) { s.click.lostReleaseSec = v; });
        make(p, L"STATIC", L"Pinch thumb + index = left click and drag. Thumb + middle = right click. Fist = pause the cursor.",
             SS_LEFT, 14, 256, 500, 36);
    }

    void buildGesturePage(HWND p) {
        scrollOn = make(p, L"BUTTON", L"Scrolling with a pose", BS_AUTOCHECKBOX | WS_TABSTOP, 14, 10, 200, 20, kScrollOn);
        scrollPose = make(p, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 220, 8, 290, 200, kScrollPose);
        for (int i = 0; i < kPoseCount; ++i) addItem(scrollPose, kPoses[i].label);
        addSlider(p, 38, L"Scroll speed", 100, 2000, false, L"",
                  [](const Settings& s) { return s.scroll.gain; }, [](Settings& s, double v) { s.scroll.gain = v; });
        invert = make(p, L"BUTTON", L"Reverse scroll direction", BS_AUTOCHECKBOX | WS_TABSTOP, 14, 94, 260, 20, kInvert);
        addSlider(p, 124, L"Swipe length needed", 0.5, 3, false, L"",
                  [](const Settings& s) { return s.swipe.minDistance; }, [](Settings& s, double v) { s.swipe.minDistance = v; });
        addSlider(p, 178, L"Swipe speed needed", 1, 10, false, L"higher = needs a faster flick",
                  [](const Settings& s) { return s.swipe.minSpeed; }, [](Settings& s, double v) { s.swipe.minSpeed = v; });
        addSlider(p, 232, L"Pause after a swipe (seconds)", 0.2, 2, false, L"",
                  [](const Settings& s) { return s.swipe.cooldown; }, [](Settings& s, double v) { s.swipe.cooldown = v; });
        addSlider(p, 286, L"Finger counts as straight above", 1.2, 2.2, false, L"pose detection",
                  [](const Settings& s) { return s.poses.extendedMin; }, [](Settings& s, double v) { s.poses.extendedMin = v; });
        addSlider(p, 340, L"Finger counts as curled below", 0.8, 1.5, false, L"pose detection",
                  [](const Settings& s) { return s.poses.curledMax; }, [](Settings& s, double v) { s.poses.curledMax = v; });
    }

    void buildShortcutPage(HWND p) {
        make(p, L"STATIC", L"Hold a pose and swipe your hand to run a shortcut or open something.", SS_LEFT, 14, 10, 500, 20);
        bindList = makeList(p, kList1, 10, 36, 508, 270, L"Pose", L"Swipe", L"Does");
        make(p, L"BUTTON", L"Add...", BS_PUSHBUTTON | WS_TABSTOP, 10, 316, 90, 28, kBindAdd);
        make(p, L"BUTTON", L"Edit...", BS_PUSHBUTTON | WS_TABSTOP, 106, 316, 90, 28, kBindEdit);
        make(p, L"BUTTON", L"Remove", BS_PUSHBUTTON | WS_TABSTOP, 202, 316, 90, 28, kBindRemove);
        make(p, L"BUTTON", L"Reset list", BS_PUSHBUTTON | WS_TABSTOP, 428, 316, 90, 28, kBindReset);
    }

    void buildAppsPage(HWND p) {
        make(p, L"STATIC", L"Hold a pose still until the bar fills to open an app, file, folder or website.", SS_LEFT, 14, 10, 500, 20);
        appList = makeList(p, kList2, 10, 36, 508, 190, L"Pose", L"Name", L"Opens");
        make(p, L"BUTTON", L"Add...", BS_PUSHBUTTON | WS_TABSTOP, 10, 234, 90, 28, kAppAdd);
        make(p, L"BUTTON", L"Edit...", BS_PUSHBUTTON | WS_TABSTOP, 106, 234, 90, 28, kAppEdit);
        make(p, L"BUTTON", L"Remove", BS_PUSHBUTTON | WS_TABSTOP, 202, 234, 90, 28, kAppRemove);
        addSlider(p, 276, L"Hold time (seconds)", 0.3, 3, false, L"",
                  [](const Settings& s) { return s.launch.dwell; }, [](Settings& s, double v) { s.launch.dwell = v; });
        addSlider(p, 332, L"Wait between launches (seconds)", 0.5, 10, false, L"",
                  [](const Settings& s) { return s.launch.cooldown; }, [](Settings& s, double v) { s.launch.cooldown = v; });
    }

    // -- state -> controls --
    void sliderToControl(const Row& r) {
        const double v = r.get(ws);
        const double t = r.hi > r.lo ? (v - r.lo) / (r.hi - r.lo) : 0;
        SendMessageW(r.slider, TBM_SETPOS, TRUE, std::lround(std::fmin(1.0, std::fmax(0.0, t)) * 1000));
        SetWindowTextW(r.value, numText(v, r.isInt).c_str());
    }

    void fillMonitors() {
        SendMessageW(monitorCombo, CB_RESETCONTENT, 0, 0);
        addItem(monitorCombo, L"Main screen");
        addItem(monitorCombo, L"All screens together");
        int count = monitorCount < 2 ? 1 : monitorCount;
        for (int i = 2; i <= count; ++i) addItem(monitorCombo, L"Screen " + std::to_wstring(i));
        const int m = ws.cursor.monitor;
        if (m > count) {  // a saved screen that is not connected right now
            for (int i = count + 1; i <= m; ++i) addItem(monitorCombo, L"Screen " + std::to_wstring(i) + L" (not connected)");
        }
        const int idx = m == -1 ? 1 : (m <= 1 ? 0 : m);
        SendMessageW(monitorCombo, CB_SETCURSEL, size_t(idx), 0);
    }

    static std::wstring actionText(const Binding& b) {
        if (!b.run.empty()) return L"Open " + widen(b.run);
        std::wstring s = widen(b.label);
        if (b.repeat > 1) s += L"  x" + std::to_wstring(b.repeat);
        return s;
    }

    void fillBindings() {
        SendMessageW(bindList, LVM_DELETEALLITEMS, 0, 0);
        for (size_t i = 0; i < ws.bindings.size(); ++i) {
            const auto& b = ws.bindings[i];
            LVITEMW it{};
            it.mask = LVIF_TEXT;
            it.iItem = int(i);
            it.pszText = const_cast<wchar_t*>(L"");
            SendMessageW(bindList, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&it));
            setCell(bindList, int(i), 0, poseLabel(b.pose));
            setCell(bindList, int(i), 1, dirLabel(b.dir));
            setCell(bindList, int(i), 2, actionText(b));
        }
    }

    void fillApps() {
        SendMessageW(appList, LVM_DELETEALLITEMS, 0, 0);
        for (size_t i = 0; i < ws.launch.apps.size(); ++i) {
            const auto& a = ws.launch.apps[i];
            LVITEMW it{};
            it.mask = LVIF_TEXT;
            it.iItem = int(i);
            it.pszText = const_cast<wchar_t*>(L"");
            SendMessageW(appList, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&it));
            setCell(appList, int(i), 0, poseLabel(a.pose));
            setCell(appList, int(i), 1, widen(a.label));
            setCell(appList, int(i), 2, widen(a.run));
        }
    }

    void refresh() {
        for (const auto& r : rows) sliderToControl(r);
        fillMonitors();
        SendMessageW(landmarkCombo, CB_SETCURSEL, ws.cursor.landmark == 8 ? 2 : (ws.cursor.landmark == 5 ? 1 : 0), 0);
        SendMessageW(hold, BM_SETCHECK, ws.cursor.holdClicks ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(jump, BM_SETCHECK, ws.cursor.jumpGuard ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(scrollOn, BM_SETCHECK, ws.scroll.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(invert, BM_SETCHECK, ws.scroll.invert ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(scrollPose, CB_SETCURSEL, size_t(poseIndex(ws.scroll.pose)), 0);
        fillBindings();
        fillApps();
    }

    void showPage(int i) {
        for (int k = 0; k < 5; ++k) ShowWindow(pages[k], k == i ? SW_SHOW : SW_HIDE);
    }

    // -- editing --
    int selected(HWND list) { return int(SendMessageW(list, LVM_GETNEXTITEM, size_t(-1), LVNI_SELECTED)); }

    // Apply a tentative change only if the whole configuration stays valid.
    bool commit(const Settings& candidate) {
        std::string err;
        if (!settings::validate(candidate, err)) {
            MessageBoxW(hwnd, widen(err).c_str(), L"Hollow", MB_ICONWARNING | MB_OK);
            return false;
        }
        ws = candidate;
        return true;
    }

    bool editBinding(Binding& b, bool isNew) {
        std::vector<FormField> f(7);
        f[0].label = L"Pose";
        for (int i = 0; i < kPoseCount; ++i) f[0].options.push_back(kPoses[i].label);
        f[0].sel = poseIndex(b.pose);
        f[1].label = L"Swipe";
        for (Direction d : {Direction::Left, Direction::Right, Direction::Up, Direction::Down}) f[1].options.push_back(dirLabel(d));
        f[1].sel = int(b.dir);
        f[2].label = L"Pick an action";
        f[2].options.push_back(L"(type your own below)");
        for (int i = 0; i < kPresetCount; ++i) f[2].options.push_back(kPresets[i].label);
        f[3].label = L"Keys (like ctrl+win+left)";
        f[3].text = b.run.empty() ? widen(b.label) : L"";
        f[4].label = L"Repeat key press";
        f[4].text = std::to_wstring(b.repeat);
        f[5].label = L"Or open this";
        f[5].text = widen(b.run);
        f[5].browse = true;
        f[6].label = L"Arguments (optional)";
        f[6].text = widen(b.args);
        if (isNew) { f[3].text = L""; }

        auto onChange = [](int idx, FormState& st) {
            if (idx != 2) return;
            const int p = (*st.fields)[2].sel - 1;
            if (p < 0 || p >= kPresetCount) return;
            SetWindowTextW(st.ctl[3], widen(kPresets[p].keys).c_str());
            SetWindowTextW(st.ctl[4], std::to_wstring(kPresets[p].repeat).c_str());
            SetWindowTextW(st.ctl[5], L"");
            SetWindowTextW(st.ctl[6], L"");
        };
        auto check = [](std::vector<FormField>& v) -> std::wstring {
            const std::wstring run = trim(v[5].text), keys = trim(v[3].text);
            if (run.empty() && keys.empty()) return L"Pick an action, type some keys (like ctrl+win+left), or choose something to open.";
            if (run.empty()) {
                Binding probe;
                std::string err;
                if (!settings::setChord(probe, narrow(keys), err)) return widen(err);
            }
            const std::wstring rep = trim(v[4].text);
            int n = 0;
            for (wchar_t c : rep) { if (c < L'0' || c > L'9') { n = -1; break; } n = n * 10 + (c - L'0'); if (n > 1000) break; }
            if (run.empty() && (rep.empty() || n < 1 || n > 50)) return L"Repeat must be a whole number from 1 to 50.";
            return L"";
        };
        if (!runForm(hwnd, isNew ? L"Add a shortcut" : L"Edit shortcut", f, onChange, check)) return false;

        Binding nb;
        nb.pose = kPoses[f[0].sel].pose;
        nb.dir = Direction(f[1].sel);
        const std::wstring run = trim(f[5].text);
        if (!run.empty()) {
            nb.run = narrow(run);
            nb.args = narrow(trim(f[6].text));
            nb.label = nb.run;
        } else {
            std::string err;
            settings::setChord(nb, narrow(trim(f[3].text)), err);
            nb.repeat = _wtoi(trim(f[4].text).c_str());
        }
        b = nb;
        return true;
    }

    bool editApp(LaunchApp& a, bool isNew) {
        std::vector<FormField> f(4);
        f[0].label = L"Pose";
        for (int i = 0; i < kPoseCount; ++i) f[0].options.push_back(kPoses[i].label);
        f[0].sel = poseIndex(a.pose);
        f[1].label = L"Name";
        f[1].text = widen(a.label);
        f[2].label = L"Opens (program, file, folder or website)";
        f[2].text = widen(a.run);
        f[2].browse = true;
        f[3].label = L"Arguments (optional)";
        f[3].text = widen(a.args);
        auto check = [](std::vector<FormField>& v) -> std::wstring {
            return trim(v[2].text).empty() ? L"Say what to open: choose a program with the ... button, or type a folder or web address." : L"";
        };
        if (!runForm(hwnd, isNew ? L"Add an app" : L"Edit app", f, nullptr, check)) return false;
        LaunchApp na;
        na.pose = kPoses[f[0].sel].pose;
        na.run = narrow(trim(f[2].text));
        na.args = narrow(trim(f[3].text));
        na.label = trim(f[1].text).empty() ? na.run : narrow(trim(f[1].text));
        a = na;
        return true;
    }

    void onCommand(int id, int code, HWND src) {
        switch (id) {
            case kSave: {
                std::string err;
                if (!settings::validate(ws, err)) { MessageBoxW(hwnd, widen(err).c_str(), L"Hollow", MB_ICONWARNING | MB_OK); break; }
                saved = ws;
                MessageBoxW(hwnd, L"Saved. The new settings are active now.", L"Hollow", MB_ICONINFORMATION | MB_OK);
                break;
            }
            case kClose: DestroyWindow(hwnd); break;
            case kDefaults: {
                if (MessageBoxW(hwnd, L"Put every setting back to the default? (Your calibrated area is kept. Nothing changes until you press Save.)",
                                L"Hollow", MB_YESNO | MB_ICONQUESTION) != IDYES) break;
                Settings d = settings::defaults();
                d.cursor.x0 = ws.cursor.x0; d.cursor.y0 = ws.cursor.y0; d.cursor.x1 = ws.cursor.x1; d.cursor.y1 = ws.cursor.y1;
                ws = d;
                refresh();
                break;
            }
            case kCalibrate: calibrate = true; break;
            case kMonitor:
                if (code == CBN_SELCHANGE) {
                    const int i = int(SendMessageW(monitorCombo, CB_GETCURSEL, 0, 0));
                    ws.cursor.monitor = i == 0 ? 1 : (i == 1 ? -1 : i);
                }
                break;
            case kLandmark:
                if (code == CBN_SELCHANGE) {
                    const auto sel = SendMessageW(landmarkCombo, CB_GETCURSEL, 0, 0);
                    ws.cursor.landmark = sel == 2 ? 8 : (sel == 1 ? 5 : gesture::kPalmAnchor);
                }
                break;
            case kScrollPose:
                if (code == CBN_SELCHANGE) {
                    Settings c = ws;
                    c.scroll.pose = kPoses[SendMessageW(scrollPose, CB_GETCURSEL, 0, 0)].pose;
                    if (!commit(c)) SendMessageW(scrollPose, CB_SETCURSEL, size_t(poseIndex(ws.scroll.pose)), 0);
                }
                break;
            case kScrollOn: {
                Settings c = ws;
                c.scroll.enabled = SendMessageW(scrollOn, BM_GETCHECK, 0, 0) == BST_CHECKED;
                if (!commit(c)) SendMessageW(scrollOn, BM_SETCHECK, ws.scroll.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
                break;
            }
            case kHold: ws.cursor.holdClicks = SendMessageW(hold, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
            case kJump: ws.cursor.jumpGuard = SendMessageW(jump, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
            case kInvert: ws.scroll.invert = SendMessageW(invert, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
            case kBindAdd: {
                Binding b;
                b.pose = Pose::Three;
                b.dir = Direction::Left;
                if (editBinding(b, true)) {
                    Settings c = ws;
                    c.bindings.push_back(b);
                    if (commit(c)) fillBindings();
                }
                break;
            }
            case kBindEdit: {
                const int i = selected(bindList);
                if (i < 0) break;
                Binding b = ws.bindings[size_t(i)];
                if (editBinding(b, false)) {
                    Settings c = ws;
                    c.bindings[size_t(i)] = b;
                    if (commit(c)) fillBindings();
                }
                break;
            }
            case kBindRemove: {
                const int i = selected(bindList);
                if (i < 0) break;
                ws.bindings.erase(ws.bindings.begin() + i);
                fillBindings();
                break;
            }
            case kBindReset:
                if (MessageBoxW(hwnd, L"Replace the shortcut list with the default one?", L"Hollow", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                    Settings c = ws;
                    c.bindings = settings::defaults().bindings;
                    if (commit(c)) fillBindings();
                }
                break;
            case kAppAdd: {
                LaunchApp a;
                a.pose = Pose::Pinky;
                for (const auto& p : kPoses) {  // first pose not used yet
                    bool used = false;
                    for (const auto& x : ws.launch.apps) used = used || x.pose == p.pose;
                    for (const auto& x : ws.bindings) used = used || x.pose == p.pose;
                    if (ws.scroll.enabled && ws.scroll.pose == p.pose) used = true;
                    if (!used) { a.pose = p.pose; break; }
                }
                if (editApp(a, true)) {
                    Settings c = ws;
                    c.launch.apps.push_back(a);
                    if (commit(c)) fillApps();
                }
                break;
            }
            case kAppEdit: {
                const int i = selected(appList);
                if (i < 0) break;
                LaunchApp a = ws.launch.apps[size_t(i)];
                if (editApp(a, false)) {
                    Settings c = ws;
                    c.launch.apps[size_t(i)] = a;
                    if (commit(c)) fillApps();
                }
                break;
            }
            case kAppRemove: {
                const int i = selected(appList);
                if (i < 0) break;
                ws.launch.apps.erase(ws.launch.apps.begin() + i);
                fillApps();
                break;
            }
            default: break;
        }
        (void)src;
    }

    void onSlider(HWND s) {
        for (auto& r : rows) {
            if (r.slider != s) continue;
            const double t = double(SendMessageW(s, TBM_GETPOS, 0, 0)) / 1000.0;
            double v = r.lo + t * (r.hi - r.lo);
            if (r.isInt) v = std::round(v);
            r.set(ws, v);
            SetWindowTextW(r.value, numText(v, r.isInt).c_str());
            return;
        }
    }

    static LRESULT CALLBACK mainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        auto* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (self) {
            switch (msg) {
                case WM_COMMAND: self->onCommand(LOWORD(wp), HIWORD(wp), reinterpret_cast<HWND>(lp)); return 0;
                case WM_HSCROLL: self->onSlider(reinterpret_cast<HWND>(lp)); return 0;
                case WM_NOTIFY: {
                    auto* nm = reinterpret_cast<NMHDR*>(lp);
                    if (nm->hwndFrom == self->tab && nm->code == TCN_SELCHANGE)
                        self->showPage(int(SendMessageW(self->tab, TCM_GETCURSEL, 0, 0)));
                    else if (nm->code == NM_DBLCLK && nm->hwndFrom == self->bindList)
                        self->onCommand(kBindEdit, 0, nullptr);
                    else if (nm->code == NM_DBLCLK && nm->hwndFrom == self->appList)
                        self->onCommand(kAppEdit, 0, nullptr);
                    return 0;
                }
                case WM_CLOSE: DestroyWindow(h); return 0;
                case WM_DESTROY: self->hwnd = nullptr; self->rows.clear(); return 0;
            }
        }
        return DefWindowProcW(h, msg, wp, lp);
    }
};

SettingsWindow::SettingsWindow() : p_(new Impl) {}
SettingsWindow::~SettingsWindow() {
    if (p_ && p_->hwnd) DestroyWindow(p_->hwnd);
}

bool SettingsWindow::isOpen() const { return p_->hwnd != nullptr; }

void SettingsWindow::open(const Settings& current, int monitorCount) {
    if (p_->hwnd) {  // already open: bring it forward, keep the user's unsaved edits
        ShowWindow(p_->hwnd, SW_RESTORE);
        SetForegroundWindow(p_->hwnd);
        return;
    }
    p_->ws = current;
    p_->monitorCount = monitorCount;
    p_->rows.clear();
    p_->build();
    p_->refresh();
    ShowWindow(p_->hwnd, SW_SHOW);
    SetForegroundWindow(p_->hwnd);
}

void SettingsWindow::pump() {
    if (!p_->hwnd) return;
    // Filtered to this window (and its children) so the camera preview window keeps its own keystrokes.
    MSG m;
    while (p_->hwnd && PeekMessageW(&m, p_->hwnd, 0, 0, PM_REMOVE)) {
        if (IsDialogMessageW(p_->hwnd, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

std::optional<Settings> SettingsWindow::takeSaved() {
    auto s = std::move(p_->saved);
    p_->saved.reset();
    return s;
}

bool SettingsWindow::takeCalibrateRequest() {
    const bool c = p_->calibrate;
    p_->calibrate = false;
    return c;
}

}  // namespace hollow::ui
