#include "settings/settings.h"

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>

namespace hollow::settings {

using json = nlohmann::json;
using gesture::Pose;

const char* directionName(Direction d) {
    switch (d) {
        case Direction::Left: return "left";
        case Direction::Right: return "right";
        case Direction::Up: return "up";
        default: return "down";
    }
}

namespace {

struct ParseError { std::string msg; };
[[noreturn]] void fail(const std::string& m) { throw ParseError{m}; }

Binding makeBinding(Pose p, Direction d, std::initializer_list<const char*> names) {
    Binding b{p, d, {}, {}};
    for (const char* n : names) {
        b.keys.push_back(*input::keyFromName(n));
        if (!b.label.empty()) b.label += "+";
        b.label += n;
    }
    return b;
}

double number(const json& o, const char* key, double def, const std::string& ctx, double lo, double hi) {
    if (!o.contains(key)) return def;
    const json& v = o[key];
    if (!v.is_number()) fail(ctx + "." + key + ": expected a number");
    const double d = v.get<double>();
    if (d < lo || d > hi) {
        std::ostringstream m;
        m << ctx << "." << key << ": " << d << " is out of range [" << lo << ", " << hi << "]";
        fail(m.str());
    }
    return d;
}

bool boolean(const json& o, const char* key, bool def, const std::string& ctx) {
    if (!o.contains(key)) return def;
    if (!o[key].is_boolean()) fail(ctx + "." + key + ": expected true or false");
    return o[key].get<bool>();
}

const json& object(const json& root, const char* key, const char* ctx, const json& empty) {
    if (!root.contains(key)) return empty;
    if (!root[key].is_object()) fail(std::string(ctx) + ": expected an object");
    return root[key];
}

// Keys starting with "_" are comments.
void warnUnknown(const json& o, std::initializer_list<const char*> allowed, const std::string& ctx,
                 std::vector<std::string>& warnings) {
    std::set<std::string> ok(allowed.begin(), allowed.end());
    for (auto it = o.begin(); it != o.end(); ++it)
        if (!it.key().empty() && it.key()[0] != '_' && !ok.count(it.key()))
            warnings.push_back("unknown setting '" + ctx + (ctx.empty() ? "" : ".") + it.key() + "' ignored");
}

Pose poseOf(const json& v, const std::string& ctx, bool allowFist) {
    if (!v.is_string()) fail(ctx + ": expected a pose name (two, three, horns, pinky, three_low, ring_pinky)");
    const auto p = gesture::poseFromName(v.get<std::string>());
    if (!p) fail(ctx + ": unknown pose '" + v.get<std::string>() + "' (use two, three, horns, pinky, three_low or ring_pinky)");
    if (*p == Pose::Fist && !allowFist) fail(ctx + ": 'fist' is reserved for the clutch");
    return *p;
}

}  // namespace

Settings defaults() {
    Settings s;
    s.bindings = {
        makeBinding(Pose::Three, Direction::Left, {"ctrl", "win", "left"}),
        makeBinding(Pose::Three, Direction::Right, {"ctrl", "win", "right"}),
        makeBinding(Pose::Three, Direction::Up, {"win", "tab"}),
        makeBinding(Pose::Three, Direction::Down, {"win", "d"}),
        makeBinding(Pose::Horns, Direction::Left, {"alt", "shift", "tab"}),
        makeBinding(Pose::Horns, Direction::Right, {"alt", "tab"}),
    };
    s.launch.apps = {
        {Pose::Pinky, "notepad.exe", "", "Notepad"},
        {Pose::ThreeLow, "calc.exe", "", "Calculator"},
        {Pose::RingPinky, "explorer.exe", "", "File Explorer"},
    };
    return s;
}

bool parse(const std::string& text, Settings& out, std::string& err) {
    Settings s = defaults();
    try {
        const json root = json::parse(text);
        if (!root.is_object()) fail("config must be a JSON object");
        json empty = json::object();
        warnUnknown(root, {"version", "cursor", "click", "poses", "scroll", "swipe", "bindings", "safety", "launch"},
                    "", s.warnings);
        if (root.contains("version")) {
            if (!root["version"].is_number_integer() || root["version"].get<int>() > 2)
                fail("version: this build understands config version 2 or older");
        }

        // cursor
        {
            const json& o = object(root, "cursor", "cursor", empty);
            warnUnknown(o, {"landmark", "active_region", "monitor", "min_cutoff", "beta"}, "cursor", s.warnings);
            if (o.contains("monitor")) {
                const json& m = o["monitor"];
                if (m.is_string() && m.get<std::string>() == "primary") s.cursor.monitor = 1;
                else if (m.is_string() && m.get<std::string>() == "all") s.cursor.monitor = -1;
                else if (m.is_number_integer() && m.get<int>() >= 1 && m.get<int>() <= 16) s.cursor.monitor = m.get<int>();
                else fail("cursor.monitor: use \"primary\", \"all\" or a monitor number 1-16 (1 = primary)");
            }
            s.cursor.landmark = int(number(o, "landmark", s.cursor.landmark, "cursor", 0, 20));
            s.cursor.minCutoff = number(o, "min_cutoff", s.cursor.minCutoff, "cursor", 0.01, 100);
            s.cursor.beta = number(o, "beta", s.cursor.beta, "cursor", 0, 100);
            if (o.contains("active_region")) {
                const json& r = o["active_region"];
                if (!r.is_array() || r.size() != 4) fail("cursor.active_region: expected [x0, y0, x1, y1]");
                float v[4];
                for (int i = 0; i < 4; ++i) {
                    if (!r[i].is_number()) fail("cursor.active_region: expected numbers");
                    v[i] = r[i].get<float>();
                    if (v[i] < 0 || v[i] > 1) fail("cursor.active_region: values must be within 0..1");
                }
                if (!(v[0] < v[2] && v[1] < v[3])) fail("cursor.active_region: need x0 < x1 and y0 < y1");
                s.cursor.x0 = v[0]; s.cursor.y0 = v[1]; s.cursor.x1 = v[2]; s.cursor.y1 = v[3];
            }
        }
        // click
        {
            const json& o = object(root, "click", "click", empty);
            warnUnknown(o, {"down_below", "up_above", "frames", "lost_release_sec"}, "click", s.warnings);
            s.click.downBelow = number(o, "down_below", s.click.downBelow, "click", 0.01, 2);
            s.click.upAbove = number(o, "up_above", s.click.upAbove, "click", 0.01, 3);
            if (s.click.upAbove <= s.click.downBelow) fail("click: up_above must be larger than down_below");
            s.click.downFrames = s.click.upFrames = int(number(o, "frames", s.click.downFrames, "click", 1, 10));
            s.click.lostReleaseSec = number(o, "lost_release_sec", s.click.lostReleaseSec, "click", 0, 5);
        }
        // poses
        {
            const json& o = object(root, "poses", "poses", empty);
            warnUnknown(o, {"extended_min", "curled_max", "frames"}, "poses", s.warnings);
            s.poses.extendedMin = number(o, "extended_min", s.poses.extendedMin, "poses", 1.0, 3.0);
            s.poses.curledMax = number(o, "curled_max", s.poses.curledMax, "poses", 0.3, 2.0);
            if (s.poses.extendedMin <= s.poses.curledMax) fail("poses: extended_min must be larger than curled_max");
            s.poses.frames = int(number(o, "frames", s.poses.frames, "poses", 1, 15));
        }
        // scroll
        {
            const json& o = object(root, "scroll", "scroll", empty);
            warnUnknown(o, {"enabled", "pose", "gain", "invert", "deadzone"}, "scroll", s.warnings);
            s.scroll.enabled = boolean(o, "enabled", s.scroll.enabled, "scroll");
            if (o.contains("pose")) s.scroll.pose = poseOf(o["pose"], "scroll.pose", false);
            s.scroll.gain = number(o, "gain", s.scroll.gain, "scroll", 1, 100000);
            s.scroll.invert = boolean(o, "invert", s.scroll.invert, "scroll");
            s.scroll.deadzone = number(o, "deadzone", s.scroll.deadzone, "scroll", 0, 1);
        }
        // swipe
        {
            const json& o = object(root, "swipe", "swipe", empty);
            warnUnknown(o, {"min_distance", "max_time", "min_speed", "dominance", "cooldown"}, "swipe", s.warnings);
            s.swipe.minDistance = number(o, "min_distance", s.swipe.minDistance, "swipe", 0.1, 20);
            s.swipe.maxTime = number(o, "max_time", s.swipe.maxTime, "swipe", 0.1, 3);
            s.swipe.minSpeed = number(o, "min_speed", s.swipe.minSpeed, "swipe", 0.1, 100);
            s.swipe.dominance = number(o, "dominance", s.swipe.dominance, "swipe", 1, 10);
            s.swipe.cooldown = number(o, "cooldown", s.swipe.cooldown, "swipe", 0, 5);
        }
        // bindings (replace the defaults when present)
        if (root.contains("bindings")) {
            const json& arr = root["bindings"];
            if (!arr.is_array()) fail("bindings: expected an array");
            s.bindings.clear();
            for (size_t i = 0; i < arr.size(); ++i) {
                const std::string ctx = "bindings[" + std::to_string(i) + "]";
                const json& b = arr[i];
                if (!b.is_object()) fail(ctx + ": expected an object");
                warnUnknown(b, {"pose", "swipe", "keys"}, ctx, s.warnings);
                if (!b.contains("pose") || !b.contains("swipe") || !b.contains("keys"))
                    fail(ctx + ": needs \"pose\", \"swipe\" and \"keys\"");
                Binding bind{poseOf(b["pose"], ctx + ".pose", false), Direction::Left, {}, {}};
                if (!b["swipe"].is_string()) fail(ctx + ".swipe: expected left, right, up or down");
                const std::string d = b["swipe"].get<std::string>();
                if (d == "left") bind.dir = Direction::Left;
                else if (d == "right") bind.dir = Direction::Right;
                else if (d == "up") bind.dir = Direction::Up;
                else if (d == "down") bind.dir = Direction::Down;
                else fail(ctx + ".swipe: unknown direction '" + d + "' (left, right, up, down)");
                if (!b["keys"].is_array() || b["keys"].empty()) fail(ctx + ".keys: expected a non-empty array of key names");
                for (const auto& k : b["keys"]) {
                    if (!k.is_string()) fail(ctx + ".keys: key names must be strings");
                    const auto key = input::keyFromName(k.get<std::string>());
                    if (!key) fail(ctx + ".keys: unknown key '" + k.get<std::string>() + "'");
                    bind.keys.push_back(*key);
                    if (!bind.label.empty()) bind.label += "+";
                    bind.label += k.get<std::string>();
                }
                for (const auto& other : s.bindings)
                    if (other.pose == bind.pose && other.dir == bind.dir)
                        fail(ctx + ": pose '" + gesture::poseName(bind.pose) + "' + swipe " + directionName(bind.dir) +
                             " is already bound");
                s.bindings.push_back(std::move(bind));
            }
        }
        // launch (the "apps" list replaces the default apps when present)
        if (root.contains("launch")) {
            const json& o = object(root, "launch", "launch", empty);
            warnUnknown(o, {"dwell_sec", "cooldown_sec", "apps"}, "launch", s.warnings);
            s.launch.dwell = number(o, "dwell_sec", s.launch.dwell, "launch", 0.3, 5);
            s.launch.cooldown = number(o, "cooldown_sec", s.launch.cooldown, "launch", 0, 30);
            if (o.contains("apps")) {
                const json& arr = o["apps"];
                if (!arr.is_array()) fail("launch.apps: expected an array");
                s.launch.apps.clear();
                for (size_t i = 0; i < arr.size(); ++i) {
                    const std::string ctx = "launch.apps[" + std::to_string(i) + "]";
                    const json& a = arr[i];
                    if (!a.is_object()) fail(ctx + ": expected an object");
                    warnUnknown(a, {"pose", "run", "args", "label"}, ctx, s.warnings);
                    if (!a.contains("pose") || !a.contains("run")) fail(ctx + ": needs \"pose\" and \"run\"");
                    LaunchApp app{poseOf(a["pose"], ctx + ".pose", false), {}, {}, {}};
                    if (!a["run"].is_string() || a["run"].get<std::string>().empty())
                        fail(ctx + ".run: expected a program, file, folder or URL");
                    app.run = a["run"].get<std::string>();
                    if (a.contains("args")) {
                        if (!a["args"].is_string()) fail(ctx + ".args: expected a string");
                        app.args = a["args"].get<std::string>();
                    }
                    if (a.contains("label")) {
                        if (!a["label"].is_string()) fail(ctx + ".label: expected a string");
                        app.label = a["label"].get<std::string>();
                    }
                    if (app.label.empty()) app.label = app.run;
                    s.launch.apps.push_back(std::move(app));
                }
            }
        }
        for (size_t i = 0; i < s.launch.apps.size(); ++i) {
            const auto& a = s.launch.apps[i];
            const std::string ctx = "launch.apps[" + std::to_string(i) + "]";
            const std::string pn = gesture::poseName(a.pose);
            for (size_t j = 0; j < i; ++j)
                if (s.launch.apps[j].pose == a.pose) fail(ctx + ": pose '" + pn + "' already launches another app");
            if (s.scroll.enabled && a.pose == s.scroll.pose)
                fail(ctx + ": pose '" + pn + "' is used for scrolling; change one of them");
            for (const auto& b : s.bindings)
                if (b.pose == a.pose) fail(ctx + ": pose '" + pn + "' is used for swipe bindings; change one of them");
        }
        if (s.scroll.enabled)
            for (const auto& b : s.bindings)
                if (b.pose == s.scroll.pose)
                    fail(std::string("pose '") + gesture::poseName(b.pose) +
                         "' is used for both scroll and a swipe binding; change one of them");

        out = std::move(s);
        return true;
    } catch (const ParseError& e) {
        err = e.msg;
    } catch (const json::exception& e) {
        err = e.what();
    }
    return false;
}

bool loadFile(const std::string& path, Settings& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open " + path; return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    return parse(ss.str(), out, err);
}

bool saveCalibration(const std::string& path, float x0, float y0, float x1, float y1, std::string& err) {
    if (!(x0 >= 0 && y0 >= 0 && x1 <= 1 && y1 <= 1 && x0 < x1 && y0 < y1)) { err = "calibration region is invalid"; return false; }
    try {
        const std::filesystem::path p(path);
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
        json j = {{"version", 1}, {"active_region", {x0, y0, x1, y1}}};
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        if (!f) { err = "cannot write " + path; return false; }
        f << j.dump(2) << "\n";
        if (!f) { err = "cannot write " + path; return false; }
        return true;
    } catch (const std::exception& e) {
        err = e.what();
        return false;
    }
}

bool loadCalibration(const std::string& path, Settings& s, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;  // no calibration yet: not an error
    try {
        std::stringstream ss;
        ss << f.rdbuf();
        const json j = json::parse(ss.str());
        const json& r = j.at("active_region");
        if (!r.is_array() || r.size() != 4) { err = "calibration: active_region must be [x0, y0, x1, y1]"; return false; }
        float v[4];
        for (int i = 0; i < 4; ++i) {
            if (!r[i].is_number()) { err = "calibration: active_region must hold numbers"; return false; }
            v[i] = r[i].get<float>();
            if (v[i] < 0 || v[i] > 1) { err = "calibration: values must be within 0..1"; return false; }
        }
        if (!(v[2] - v[0] >= 0.1f && v[3] - v[1] >= 0.1f)) { err = "calibration: region too small or reversed"; return false; }
        s.cursor.x0 = v[0]; s.cursor.y0 = v[1]; s.cursor.x1 = v[2]; s.cursor.y1 = v[3];
        return true;
    } catch (const std::exception& e) {
        err = std::string("calibration: ") + e.what();
        return false;
    }
}

}  // namespace hollow::settings
