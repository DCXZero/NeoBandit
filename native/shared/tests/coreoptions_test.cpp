// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "coreoptions/coreoptions.h"

#include <algorithm>
#include <stdexcept>

using namespace lemuroid;
using namespace lemuroid::coreoptions;

namespace {

const catalog::SystemCoreConfig& configOf(const std::string& systemId, const std::string& coreId) {
    for (const auto& config : catalog::findSystemById(systemId)->cores) {
        if (config.coreId == coreId) return config;
    }
    throw std::runtime_error("no config");
}

std::string valueOf(const std::vector<CoreVariable>& options, const std::string& key) {
    for (const auto& option : options) {
        if (option.key == key) return option.value;
    }
    return "<none>";
}

} // namespace

TEST_CASE("Core option keys") {
    CHECK(preferenceKey("fceumm_palette", "fceumm") == "cv_fceumm_fceumm_palette");
    CHECK(originalKey("cv_fceumm_fceumm_palette", "fceumm") == "fceumm_palette");
    CHECK(originalKey("other", "fceumm") == "other");

    CHECK(isPerGame("fbneo-dipswitch-{game}-BIOS"));
    CHECK_FALSE(isPerGame("fbneo-lowpass-filter"));
    CHECK(matches("fbneo-dipswitch-{game}-BIOS", "fbneo-dipswitch-mslug-BIOS"));
    CHECK_FALSE(matches("fbneo-dipswitch-{game}-BIOS", "fbneo-dipswitch--BIOS"));
    CHECK(matches("a", "a"));
    CHECK_FALSE(matches("a", "b"));
    CHECK(resolveKey("fbneo-dipswitch-{game}-BIOS", "mslug.zip") == "fbneo-dipswitch-mslug-BIOS");
    CHECK(resolveKey("fbneo-dipswitch-{game}-BIOS", "mslug") == "fbneo-dipswitch-mslug-BIOS");
    CHECK(resolveKey("fbneo-dipswitch-{game}-BIOS", std::nullopt) == "fbneo-dipswitch-{game}-BIOS");
}

TEST_CASE("Options a game starts with") {
    const auto& nes = configOf("NES", "FCEUMM");
    auto defaults = optionsForCore(nes, {}, std::nullopt);
    CHECK(valueOf(defaults, "fceumm_ntsc_filter") == "disabled");

    auto chosen = optionsForCore(nes, {
            {"cv_fceumm_fceumm_palette", "rgb", true},
            {"cv_fceumm_fceumm_nospritelimit", "enabled", false},
            {"cv_fceumm_unknown", "x", true},
            {"cv_other_fceumm_palette", "wii-vc", true},
    }, std::nullopt);
    CHECK(valueOf(chosen, "fceumm_palette") == "rgb");
    CHECK(valueOf(chosen, "fceumm_nospritelimit") == "enabled");
    CHECK(valueOf(chosen, "unknown") == "<none>");
    // Defaults first, then the choices, in order.
    CHECK(chosen.front().key == defaults.front().key);

    // A value no longer offered is dropped.
    auto dropped = optionsForCore(nes, {{"cv_fceumm_fceumm_palette", "pal", true}}, std::nullopt);
    CHECK(valueOf(dropped, "fceumm_palette") == "<none>");

    // Linked settings follow the chosen value.
    const auto& n64 = configOf("N64", "MUPEN64_PLUS_NEXT");
    auto linked = optionsForCore(n64, {{"cv_mupen64plus_next_gles3_mupen64plus-43screensize", "640x480", true}}, std::nullopt);
    CHECK(valueOf(linked, "mupen64plus-169screensize") == "960x540");
    auto unlinked = optionsForCore(n64, {}, std::nullopt);
    CHECK(valueOf(unlinked, "mupen64plus-169screensize") == "640x360");

    // The internal resolution for all systems, and one of its own.
    CHECK(valueOf(unlinked, "mupen64plus-43screensize") == "320x240");
    auto general = optionsForCore(n64, {{RESOLUTION, "1080p", true}}, std::nullopt);
    CHECK(valueOf(general, "mupen64plus-43screensize") == "1440x1080");
    CHECK(valueOf(general, "mupen64plus-169screensize") == "1920x1080");
    auto own = optionsForCore(n64, {{"cv_mupen64plus_next_gles3_mupen64plus-43screensize", "640x480", true}, {RESOLUTION, "1080p", true}}, std::nullopt);
    CHECK(valueOf(own, "mupen64plus-43screensize") == "640x480");
    CHECK(valueOf(optionsForCore(n64, {{RESOLUTION, "nonsense", true}}, std::nullopt), "mupen64plus-43screensize") == "320x240");
    // Each step of every system that follows it is one of those offered.
    int following = 0;
    for (const auto* system : lemuroid::catalog::visibleSystems()) {
        for (const auto& core : system->cores) {
            for (const auto& setting : core.exposedSettings) {
                if (setting.resolutions.empty()) continue;
                following++;
                CHECK(setting.resolutions.size() == RESOLUTIONS.size());
                CHECK(valueOf(core.defaultSettings, setting.key) == GENERAL);
                for (const auto& step : setting.resolutions) {
                    CHECK(std::ranges::any_of(setting.values, [&](const auto& value) { return value.key == step; }));
                }
            }
        }
    }
    CHECK(following == 5);

    // Per-game keys get the game's name, and are left out without a game.
    const auto& fbneo = configOf("FBNEO", "FBNEO");
    auto game = optionsForCore(fbneo, {}, std::string("mslug.zip"));
    CHECK(valueOf(game, "fbneo-dipswitch-mslug-Unibios_mode") == "MVS");
    auto noGame = optionsForCore(fbneo, {}, std::nullopt);
    for (const auto& option : noGame) CHECK_FALSE(isPerGame(option.key));
}

TEST_CASE("NeoBandit defaults") {
    auto defaults = lemuroidDefaults("FCEUMM");
    bool found = false;
    for (const auto& variable : defaults) found = found || variable.key == "fceumm_ntsc_filter";
    CHECK(found);
    CHECK(lemuroidDefaults("NOPE").empty());
}

TEST_CASE("Core option descriptions and menus") {
    auto parsed = parseDescription("Palette; default| rgb|wii-vc ");
    REQUIRE(parsed);
    CHECK(parsed->name == "Palette");
    CHECK(parsed->values == std::vector<std::string>{"default", " rgb", "wii-vc"});
    CHECK_FALSE(parseDescription("no values"));
    CHECK(parseDescription("Empty;")->values == std::vector<std::string>{""});

    CHECK(entryValues({}, std::nullopt, {}, {"a", "b"}) == std::vector<std::string>{"a", "b"});
    CHECK(entryValues({}, std::vector<std::string>{"x"}, {}, {"a", "b"}) == std::vector<std::string>{"x"});
    CHECK(entryValues({"b", "auto", "z"}, std::nullopt, {"auto"}, {"a", "b"}) == std::vector<std::string>{"b", "auto"});

    std::vector<std::string> values{"a", "b", "c"};
    CHECK(defaultValue(values, "b", "c", "a") == "b");
    CHECK(defaultValue(values, "x", "c", "a") == "c");
    CHECK(defaultValue(values, std::nullopt, "x", "b") == "a");
    CHECK(defaultValue({}, std::nullopt, std::nullopt, "cur") == "cur");
    CHECK(currentIndex(values, "c") == 2);
    CHECK(currentIndex(values, "x") == 0);

    CHECK(isSwitch({"enabled", "disabled"}));
    CHECK(isSwitch({"disabled", "enabled", "enabled"}));
    CHECK_FALSE(isSwitch({"enabled"}));
    CHECK_FALSE(isSwitch({"enabled", "disabled", "auto"}));
}

TEST_CASE("Core options snapshot") {
    std::string json = R"({"FCEUMM": {
        "fceumm_palette": {"values": ["default", "rgb", "pal"], "default": "default"},
        "fceumm_nospritelimit": {"values": ["disabled", "enabled"], "default": "disabled"},
        "unknown": {"values": ["a"], "default": "a"}
    }})";
    auto options = snapshotOptions("FCEUMM", json);
    REQUIRE(options.size() == 2);
    CHECK(options[0].key == "fceumm_palette");
    CHECK(options[0].values == std::vector<std::string>{"default", "rgb", "pal"});
    CHECK(options[0].current == "default");
    CHECK(options[1].key == "fceumm_nospritelimit");
    CHECK(snapshotOptions("SNES9X", json).empty());
    CHECK(snapshotOptions("FCEUMM", "not json").empty());
}

TEST_CASE("DS username") {
    CHECK(dsUsername("  Lemuroid  ") == "Lemuroid");
    CHECK(dsUsername("abcdefghijklmn") == "abcdefghij");
    // é is one UTF-16 unit; an emoji is two, and isn't cut in half.
    CHECK(dsUsername("ééééééééééé") == "éééééééééé");
    CHECK(dsUsername("abcdefghi\xF0\x9F\x98\x80") == "abcdefghi");
}
