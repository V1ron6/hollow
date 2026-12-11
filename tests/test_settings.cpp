// Config parsing + validation tests (any OS).
#include <cstdio>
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
    testUnknownKeysWarnButCommentsDoNot();
    testErrors();
    testFailureLeavesOutputUntouched();
    testScrollDisabledAllowsSharedPose();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
