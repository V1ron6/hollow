#pragma once
#include <memory>
#include <optional>

#include "settings/settings.h"

namespace hollow::ui {

// Settings window (Windows): sliders, dropdowns, shortcut and app editors. Nobody has to edit JSON.
// Modeless: call pump() every frame from the thread that owns it.
class SettingsWindow {
public:
    SettingsWindow();
    ~SettingsWindow();
    SettingsWindow(const SettingsWindow&) = delete;
    SettingsWindow& operator=(const SettingsWindow&) = delete;

    // Show the window (or bring it to the front) with `current` loaded into the controls.
    void open(const settings::Settings& current, int monitorCount);
    bool isOpen() const;
    void pump();  // dispatch pending window messages

    // Set once when the user pressed Save (settings already validated).
    std::optional<settings::Settings> takeSaved();
    // True once when the user pressed "Calibrate...".
    bool takeCalibrateRequest();

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

}  // namespace hollow::ui
