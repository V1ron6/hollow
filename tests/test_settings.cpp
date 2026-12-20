// Config parsing + validation tests (any OS).
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "settings/settings.h"

using namespace hollow;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

static bool contains(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

// Parse must fail and the error must mention `part`.
static void expectError(const std::string& json, const char* part) {
    settings::Settings s;
    std::string err;
    const bool ok = settings::parse(json, s, err);
    if (ok || !contains(err, part)) {
        std::printf("FAIL expected error containing '%s' for %s\n  got ok=%d err='%s'\n", part, json.c_str(), ok, err.c_str());
        ++failures;
    }
}

static void testKeymap() {
    CHECK(input::keyFromName("Ctrl")->vk == 0x11);
    CHECK(input::keyFromName("win")->extended);
    CHECK(input::keyFromName("left")->vk == 0x25);
    CHECK(input::keyFromName("d")->vk == 'D');
    CHECK(input::keyFromName("5")->vk == '5');
    CHECK(input::keyFromName("F4")->vk == 0x73);
    CHECK(!input::keyFromName("f13"));
    CHECK(!input::keyFromName("ctrll"));
    CHECK(!input::keyFromName(""));
}

static void testEmptyConfigGivesDefaults() {
    settings::Settings s;
    std::string err;
    CHECK(settings::parse("{}", s, err));
    CHECK(s.bindings.size() == 8);
    CHECK(s.click.downBelow == 0.28);
    CHECK(s.scroll.pose == gesture::Pose::Two);
    CHECK(s.cursor.landmark == gesture::kPalmAnchor && s.cursor.holdClicks);
}

static void testShippedConfigParsesAndMatchesDefaults() {
    settings::Settings s;
    std::string err;
    CHECK(settings::loadFile(std::string(HOLLOW_SOURCE_DIR) + "/config/gestures.json", s, err));
    if (!err.empty()) std::printf("  %s\n", err.c_str());
    CHECK(s.warnings.empty());
    const auto d = settings::defaults();
    CHECK(s.bindings.size() == d.bindings.size());
    for (size_t i = 0; i < s.bindings.size() && i < d.bindings.size(); ++i)
        CHECK(s.bindings[i].label == d.bindings[i].label && s.bindings[i].dir == d.bindings[i].dir &&
              s.bindings[i].pose == d.bindings[i].pose);
    CHECK(s.click.downBelow == d.click.downBelow && s.click.upAbove == d.click.upAbove);
    CHECK(s.scroll.gain == d.scroll.gain && s.swipe.cooldown == d.swipe.cooldown);
    CHECK(s.cursor.x0 == d.cursor.x0 && s.cursor.y1 == d.cursor.y1);
    CHECK(s.launch.apps.size() == d.launch.apps.size() && s.launch.dwell == d.launch.dwell);
    for (size_t i = 0; i < d.launch.apps.size() && i < s.launch.apps.size(); ++i)
        CHECK(s.launch.apps[i].pose == d.launch.apps[i].pose && s.launch.apps[i].run == d.launch.apps[i].run);
}

static void testOverrides() {
    settings::Settings s;
    std::string err;
    CHECK(settings::parse(R"({
        "click": {"down_below": 0.2, "up_above": 0.5, "frames": 3},
        "scroll": {"pose": "horns", "invert": true, "gain": 300},
        "bindings": [ {"pose": "three", "swipe": "up", "keys": ["ctrl", "shift", "t"]} ]
    })", s, err));
    CHECK(s.click.downBelow == 0.2 && s.click.upAbove == 0.5 && s.click.downFrames == 3 && s.click.upFrames == 3);
    CHECK(s.scroll.pose == gesture::Pose::Horns && s.scroll.invert && s.scroll.gain == 300);
    CHECK(s.bindings.size() == 1 && s.bindings[0].label == "ctrl+shift+t" && s.bindings[0].keys.size() == 3);
}

static bool sameBindings(const settings::Settings& a, const settings::Settings& b) {
    if (a.bindings.size() != b.bindings.size() || a.launch.apps.size() != b.launch.apps.size()) return false;
    for (size_t i = 0; i < a.bindings.size(); ++i) {
        const auto &x = a.bindings[i], &y = b.bindings[i];
        if (x.pose != y.pose || x.dir != y.dir || x.label != y.label || x.repeat != y.repeat || x.run != y.run ||
            x.args != y.args || x.keys.size() != y.keys.size())
            return false;
        for (size_t k = 0; k < x.keys.size(); ++k)
            if (x.keys[k].vk != y.keys[k].vk || x.keys[k].extended != y.keys[k].extended) return false;
    }
    for (size_t i = 0; i < a.launch.apps.size(); ++i) {
        const auto &x = a.launch.apps[i], &y = b.launch.apps[i];
        if (x.pose != y.pose || x.run != y.run || x.args != y.args || x.label != y.label) return false;
    }
    return true;
}

static void testToJsonRoundTrip() {
    // defaults
    settings::Settings d = settings::defaults(), r;
    std::string err;
    CHECK(settings::parse(settings::toJson(d), r, err));
    CHECK(sameBindings(d, r) && r.warnings.empty());
    CHECK(r.click.downBelow == d.click.downBelow && r.poses.curledMax == d.poses.curledMax && r.swipe.cooldown == d.swipe.cooldown);
    CHECK(r.cursor.monitor == 1 && r.launch.dwell == d.launch.dwell);
    // everything changed, including run bindings, repeats, unusual monitor choices
    settings::Settings s = d;
    s.cursor.deadbandPx = 5; s.cursor.jumpGuard = false; s.cursor.maxSpeed = 7;
    s.cursor.monitor = -1; s.cursor.landmark = 8; s.cursor.minCutoff = 2.5; s.cursor.beta = 0.1;
    s.cursor.x0 = 0.2f; s.cursor.y0 = 0.15f; s.cursor.x1 = 0.85f; s.cursor.y1 = 0.9f;
    s.click.downBelow = 0.2; s.click.upAbove = 0.5; s.click.downFrames = s.click.upFrames = 4; s.click.lostReleaseSec = 0.6;
    s.poses.extendedMin = 1.7; s.poses.curledMax = 1.1; s.poses.frames = 5;
    s.scroll.enabled = false; s.scroll.pose = gesture::Pose::Three; s.scroll.gain = 900; s.scroll.invert = true;
    s.swipe.minDistance = 1.5; s.swipe.minSpeed = 4; s.swipe.cooldown = 1.1;
    s.bindings.clear();
    settings::Binding b1; b1.pose = gesture::Pose::Horns; b1.dir = settings::Direction::Up; b1.repeat = 7;
    CHECK(settings::setChord(b1, " volume_up ", err));
    settings::Binding b2; b2.pose = gesture::Pose::Horns; b2.dir = settings::Direction::Down;
    CHECK(settings::setChord(b2, "ctrl+shift+t", err));
    settings::Binding b3; b3.pose = gesture::Pose::Pinky; b3.dir = settings::Direction::Left; b3.run = "C:\\x y\\a.exe"; b3.args = "--q \"z\""; b3.label = b3.run;
    s.bindings = {b1, b2, b3};
    s.launch.dwell = 1.7; s.launch.cooldown = 4;
    s.launch.apps = {{gesture::Pose::RingPinky, "https://example.com", "", "Site"}};
    // Settings the GUI can produce for non-default monitors
    s.cursor.monitor = 3;
    CHECK(settings::validate(s, err));
    settings::Settings t;
    CHECK(settings::parse(settings::toJson(s), t, err));
    CHECK(sameBindings(s, t) && t.warnings.empty());
    CHECK(t.cursor.deadbandPx == 5 && !t.cursor.jumpGuard && t.cursor.maxSpeed == 7);
    CHECK(t.cursor.monitor == 3 && t.cursor.landmark == 8 && t.cursor.minCutoff == 2.5 && t.cursor.x0 == 0.2f && t.cursor.y1 == 0.9f);
    CHECK(t.click.downBelow == 0.2 && t.click.upFrames == 4 && t.poses.frames == 5 && !t.scroll.enabled);
    CHECK(t.scroll.pose == gesture::Pose::Three && t.scroll.gain == 900 && t.scroll.invert);
    CHECK(t.launch.dwell == 1.7 && t.launch.cooldown == 4 && t.launch.apps[0].label == "Site");
    s.cursor.monitor = -1;
    CHECK(settings::parse(settings::toJson(s), t, err) && t.cursor.monitor == -1);
}

static void testSaveFile() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "hollow_test_save" / "x";
    fs::remove_all(dir.parent_path());
    const std::string path = (dir / "gestures.json").string();
    settings::Settings s = settings::defaults(), t;
    s.scroll.gain = 777;
    std::string err;
    CHECK(settings::saveFile(path, s, err));
    CHECK(settings::loadFile(path, t, err) && t.scroll.gain == 777 && sameBindings(s, t));
    s.click.upAbove = s.click.downBelow;  // invalid: nothing may be written
    fs::remove(path);
    CHECK(!settings::saveFile(path, s, err) && !fs::exists(path));
    fs::remove_all(dir.parent_path());
}

static void testValidateAndChord() {
    settings::Settings s = settings::defaults();
    std::string err;
    CHECK(settings::validate(s, err));
    s.click.upAbove = s.click.downBelow;  // invalid
    CHECK(!settings::validate(s, err) && err.find("up_above") != std::string::npos);
    s = settings::defaults();
    s.launch.apps.push_back({gesture::Pose::Two, "a.exe", "", "a"});  // scroll pose
    CHECK(!settings::validate(s, err) && err.find("scrolling") != std::string::npos);
    settings::Binding b;
    CHECK(!settings::setChord(b, "ctrl+", err) && err.find("empty") != std::string::npos);
    CHECK(!settings::setChord(b, "ctrl+banana", err) && err.find("banana") != std::string::npos);
    CHECK(settings::setChord(b, "Ctrl + Win + Left", err) && b.label == "Ctrl+Win+Left" && b.keys.size() == 3);
}

static void testBindingExtras() {
    settings::Settings s;
    std::string err;
    CHECK(settings::parse(R"({"bindings": [
        {"pose": "three", "swipe": "up", "keys": ["volume_up"], "repeat": 5},
        {"pose": "three", "swipe": "down", "keys": ["mute"]},
        {"pose": "horns", "swipe": "left", "run": "https://example.com"},
        {"pose": "horns", "swipe": "right", "run": "C:\\a b.exe", "args": "--x"} ]})", s, err));
    CHECK(s.bindings.size() == 4 && s.bindings[0].repeat == 5 && s.bindings[0].keys[0].vk == 0xAF);
    CHECK(s.bindings[1].repeat == 1 && s.bindings[1].keys[0].vk == 0xAD);
    CHECK(s.bindings[2].keys.empty() && s.bindings[2].run == "https://example.com" && s.bindings[2].label == "https://example.com");
    CHECK(s.bindings[3].args == "--x");
    const auto d = settings::defaults();
    CHECK(d.bindings.size() == 8 && d.bindings[6].repeat == 5 && d.bindings[6].keys[0].vk == 0xAF);
    for (const char* n : {"volume_down", "play_pause", "next_track", "prev_track", "stop_media", "printscreen"})
        CHECK(input::keyFromName(n).has_value());
    expectError(R"({"bindings": [{"pose": "three", "swipe": "up", "keys": ["a"], "run": "x"}]})", "not both");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "up", "keys": ["a"], "repeat": 0}]})", "repeat");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "up", "keys": ["a"], "repeat": 99}]})", "repeat");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "up", "run": ""}]})", ".run");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "up", "run": "x", "repeat": 2}]})", "repeat");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "up"}]})", "keys");
}

static void testLaunchConfig() {
    settings::Settings s;
    std::string err;
    CHECK(settings::parse(R"({"launch": {"dwell_sec": 0.5, "cooldown_sec": 3,
        "apps": [ {"pose": "pinky", "run": "C:\\Tools\\a b.exe", "args": "--x \"y\"", "label": "Tool"},
                  {"pose": "ring_pinky", "run": "https://example.com"} ]}})", s, err));
    CHECK(s.launch.dwell == 0.5 && s.launch.cooldown == 3 && s.launch.apps.size() == 2);
    CHECK(s.launch.apps[0].run == "C:\\Tools\\a b.exe" && s.launch.apps[0].args == "--x \"y\"" && s.launch.apps[0].label == "Tool");
    CHECK(s.launch.apps[1].label == "https://example.com");  // label defaults to run
    CHECK(settings::defaults().launch.apps.size() == 3);
    // without a launch section the defaults stay
    CHECK(settings::parse("{}", s, err) && s.launch.apps.size() == 3);
}

static void testLaunchErrors() {
    expectError(R"({"launch": {"dwell_sec": 0.01}})", "out of range");
    expectError(R"({"launch": {"apps": {}}})", "expected an array");
    expectError(R"({"launch": {"apps": [{"pose": "pinky"}]}})", "needs");
    expectError(R"({"launch": {"apps": [{"pose": "pinky", "run": ""}]}})", ".run");
    expectError(R"({"launch": {"apps": [{"pose": "fist", "run": "a"}]}})", "reserved for the clutch");
    expectError(R"({"launch": {"apps": [{"pose": "pinky", "run": "a"}, {"pose": "pinky", "run": "b"}]}})", "already launches");
    expectError(R"({"launch": {"apps": [{"pose": "two", "run": "a"}]}})", "used for scrolling");
    expectError(R"({"launch": {"apps": [{"pose": "three", "run": "a"}]}})", "swipe bindings");
}

static void testAnchorSettings() {
    settings::Settings s;
    std::string err;
    CHECK(settings::parse(R"({"cursor": {"landmark": "palm", "hold_clicks": false}})", s, err));
    CHECK(s.cursor.landmark == gesture::kPalmAnchor && !s.cursor.holdClicks);
    CHECK(settings::parse(R"({"cursor": {"landmark": 8}})", s, err) && s.cursor.landmark == 8);
    expectError(R"({"cursor": {"landmark": "thumb"}})", "palm");
    expectError(R"({"cursor": {"hold_clicks": 1}})", "hold_clicks");
    // round trip keeps "palm"
    settings::Settings d = settings::defaults(), t;
    t.cursor.landmark = 8;
    CHECK(settings::parse(settings::toJson(d), t, err) && t.cursor.landmark == gesture::kPalmAnchor);
}

static void testStabilitySettings() {
    settings::Settings s;
    std::string err;
    CHECK(settings::defaults().cursor.jumpGuard && settings::defaults().cursor.deadbandPx == 2.0);
    CHECK(settings::parse(R"({"cursor": {"deadband_px": 4, "jump_guard": false, "max_speed": 9}})", s, err));
    CHECK(s.cursor.deadbandPx == 4 && !s.cursor.jumpGuard && s.cursor.maxSpeed == 9);
    expectError(R"({"cursor": {"deadband_px": -1}})", "deadband_px");
    expectError(R"({"cursor": {"max_speed": 0}})", "max_speed");
    expectError(R"({"cursor": {"jump_guard": "yes"}})", "jump_guard");
}

static void testMonitorSetting() {
    settings::Settings s;
    std::string err;
    CHECK(settings::defaults().cursor.monitor == 1);
    CHECK(settings::parse(R"({"cursor": {"monitor": "all"}})", s, err) && s.cursor.monitor == -1);
    CHECK(settings::parse(R"({"cursor": {"monitor": 2}})", s, err) && s.cursor.monitor == 2);
    CHECK(settings::parse(R"({"cursor": {"monitor": "primary"}})", s, err) && s.cursor.monitor == 1);
    expectError(R"({"cursor": {"monitor": 0}})", "cursor.monitor");
    expectError(R"({"cursor": {"monitor": "left"}})", "cursor.monitor");
}

static void testCalibrationFile() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "hollow_test_calib" / "nested";
    fs::remove_all(dir.parent_path());
    const std::string path = (dir / "calibration.json").string();
    settings::Settings s;
    std::string err;
    CHECK(!settings::loadCalibration(path, s, err) && err.empty());  // missing is not an error
    CHECK(settings::saveCalibration(path, 0.2f, 0.25f, 0.8f, 0.75f, err));  // creates the folder
    settings::Settings t;
    CHECK(settings::loadCalibration(path, t, err));
    CHECK(t.cursor.x0 == 0.2f && t.cursor.y0 == 0.25f && t.cursor.x1 == 0.8f && t.cursor.y1 == 0.75f);
    CHECK(!settings::saveCalibration(path, 0.8f, 0.2f, 0.2f, 0.8f, err) && !err.empty());  // reversed
    { std::ofstream(path) << R"({"active_region": [0.9, 0.1, 0.2, 0.8]})"; }
    err.clear();
    settings::Settings u;
    CHECK(!settings::loadCalibration(path, u, err) && !err.empty());
    CHECK(u.cursor.x0 == settings::defaults().cursor.x0);  // untouched on failure
    { std::ofstream(path) << "{ not json"; }
    err.clear();
    CHECK(!settings::loadCalibration(path, u, err) && !err.empty());
    fs::remove_all(dir.parent_path());
}

static void testUnknownKeysWarnButCommentsDoNot() {
    settings::Settings s;
    std::string err;
    CHECK(settings::parse(R"({"_note": "hi", "scrol": {}, "click": {"_x": 1, "dwn": 2}})", s, err));
    CHECK(s.warnings.size() == 2);
}

static void testErrors() {
    expectError("{", "");  // invalid JSON: any message
    expectError("[]", "JSON object");
    expectError(R"({"click": {"down_below": 0.5, "up_above": 0.3}})", "up_above");
    expectError(R"({"click": {"down_below": "x"}})", "expected a number");
    expectError(R"({"cursor": {"landmark": 99}})", "out of range");
    expectError(R"({"cursor": {"active_region": [0.9, 0.1, 0.1, 0.9]}})", "x0 < x1");
    expectError(R"({"poses": {"extended_min": 1.0, "curled_max": 1.4}})", "extended_min");
    expectError(R"({"scroll": {"pose": "fist"}})", "reserved for the clutch");
    expectError(R"({"scroll": {"pose": "banana"}})", "unknown pose");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "left", "keys": ["ctrll"]}]})", "unknown key 'ctrll'");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "sideways", "keys": ["a"]}]})", "unknown direction");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "left", "keys": []}]})", "non-empty");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "left"}]})", "needs");
    expectError(R"({"bindings": [{"pose": "three", "swipe": "left", "keys": ["a"]},
                                 {"pose": "three", "swipe": "left", "keys": ["b"]}]})", "already bound");
    expectError(R"({"bindings": [{"pose": "two", "swipe": "left", "keys": ["a"]}]})", "both scroll and a swipe");
    expectError(R"({"version": 9})", "version");
}

static void testFailureLeavesOutputUntouched() {
    settings::Settings s;
    s.click.downBelow = 0.123;
    std::string err;
    CHECK(!settings::parse(R"({"click": {"up_above": 0.01}})", s, err));
    CHECK(s.click.downBelow == 0.123);
}

static void testScrollDisabledAllowsSharedPose() {
    settings::Settings s;
    std::string err;
    CHECK(settings::parse(R"({"scroll": {"enabled": false},
                              "bindings": [{"pose": "two", "swipe": "left", "keys": ["a"]}]})", s, err));
}

int main() {
    testKeymap();
    testEmptyConfigGivesDefaults();
    testShippedConfigParsesAndMatchesDefaults();
    testOverrides();
    testAnchorSettings();
    testStabilitySettings();
    testMonitorSetting();
    testCalibrationFile();
    testToJsonRoundTrip();
    testSaveFile();
    testValidateAndChord();
    testBindingExtras();
    testLaunchConfig();
    testLaunchErrors();
    testUnknownKeysWarnButCommentsDoNot();
    testErrors();
    testFailureLeavesOutputUntouched();
    testScrollDisabledAllowsSharedPose();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
