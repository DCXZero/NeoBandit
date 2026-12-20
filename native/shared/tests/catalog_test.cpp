// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "catalog/catalog.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>

using namespace lemuroid::catalog;

TEST_CASE("every system's cores and ids are known") {
    std::set<std::string> ids, dbNames;
    for (const auto& system : allSystems()) {
        CHECK(ids.insert(system.id).second);
        CHECK(dbNames.insert(system.dbName).second);
        CHECK_FALSE(system.cores.empty());
        for (const auto& core : system.cores) {
            CHECK_MESSAGE(findCore(core.coreId) != nullptr, core.coreId);
            CHECK_FALSE(core.controllers.empty());
        }
    }
}

TEST_CASE("lookups") {
    REQUIRE(findSystemById("NES") != nullptr);
    CHECK(findSystemById("NES")->dbName == "nes");
    CHECK(findSystemByDbName("md")->id == "GENESIS");
    CHECK(findByUniqueExtension("SFC")->id == "SNES");
    CHECK(findByUniqueExtension("zip") == nullptr);
    CHECK(systemsForCore("GENESIS_PLUS_GX").size() >= 3);
    CHECK(visibleCores().size() == cores().size());
}

TEST_CASE("catalog JSON") {
    std::string json = toJson();
    CHECK(json.front() == '{');
    CHECK(json.find("\"game_system_title_nes\"") != std::string::npos);
    // Written for the comparison with the Android app's previous catalog (see the port notes).
    if (const char* path = std::getenv("LEMUROID_CATALOG_JSON")) {
        std::ofstream(path) << json;
    }
}
