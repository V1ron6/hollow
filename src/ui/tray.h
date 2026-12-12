#pragma once
#include <memory>
#include <string>
#include <vector>

namespace hollow::ui {

enum class Command { Toggle, Reload, Calibrate, TogglePreview, Settings, Quit };

// Notification-area icon with a right-click menu. Windows only.
class Tray {
public:
    Tray();
    ~Tray();
    Tray(const Tray&) = delete;
    Tray& operator=(const Tray&) = delete;

    bool ok() const;
    // Pump pending window messages (call every frame) and return what the user picked.
    std::vector<Command> poll();
    void setState(bool controlOn, bool previewShown);
    void notify(const std::string& title, const std::string& text);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

}  // namespace hollow::ui
