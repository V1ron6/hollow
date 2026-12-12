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
    CHECK(s.bindings.size() == 6);
    CHECK(s.click.downBelow == 0.28);
    CHECK(s.scroll.pose == gesture::Pose::Two);
    CHECK(s.cursor.landmark == 5);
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
    testMonitorSetting();
    testCalibrationFile();
    testLaunchConfig();
    testLaunchErrors();
    testUnknownKeysWarnButCommentsDoNot();
    testErrors();
    testFailureLeavesOutputUntouched();
    testScrollDisabledAllowsSharedPose();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
