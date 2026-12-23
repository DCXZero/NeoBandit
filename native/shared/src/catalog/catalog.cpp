// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Retrograde/Lemuroid by Filippo Scognamiglio (GameSystem.kt).

#include "catalog.h"
#include "../util/ascii.h"

#include <algorithm>
#include <utility>

#include "util/json.h"

namespace lemuroid::catalog {

namespace {

std::string lowercase(std::string text) {
    return ascii::lowercase(std::move(text));
}

bool isHidden(const GameSystem& system) {
    const auto& hidden = hiddenSystems();
    return std::find(hidden.begin(), hidden.end(), system.id) != hidden.end();
}

void writeVariable(json::Writer& w, const CoreVariable& variable) {
    w.beginObject().key("key").string(variable.key).key("value").string(variable.value).endObject();
}

void writeSetting(json::Writer& w, const ExposedSetting& setting) {
    w.beginObject();
    w.key("key").string(setting.key);
    w.key("title").string(setting.title);
    w.key("values").beginArray();
    for (const auto& value : setting.values) {
        w.beginObject().key("key").string(value.key).key("title").string(value.title).endObject();
    }
    w.endArray();
    w.key("section").number(static_cast<long long>(setting.section));
    w.key("description").string(setting.description);
    w.key("offeredValues");
    if (setting.offeredValues) w.strings(*setting.offeredValues); else w.null();
    w.key("raisesResolution").boolean(setting.raisesResolution);
    w.key("appValues").strings(setting.appValues);
    w.key("needsRestart").boolean(setting.needsRestart);
    w.endObject();
}

void writeController(json::Writer& w, const ControllerConfig& controller) {
    w.beginObject();
    w.key("name").string(controller.name);
    w.key("displayName").string(controller.displayName);
    w.key("touchControllerID").string(controller.touchControllerId);
    w.key("allowTouchRotation").boolean(controller.allowTouchRotation);
    w.key("allowTouchOverlay").boolean(controller.allowTouchOverlay);
    w.key("landscapeSideMaxFraction");
    if (controller.landscapeSideMaxFraction) w.number(*controller.landscapeSideMaxFraction); else w.null();
    w.key("mergeDPADAndLeftStickEvents").boolean(controller.mergeDPADAndLeftStickEvents);
    w.key("mergeIntoDPADOnly").boolean(controller.mergeIntoDPADOnly);
    w.key("libretroDescriptor").string(controller.libretroDescriptor);
    w.key("libretroId");
    if (controller.libretroId) w.number(static_cast<long long>(*controller.libretroId)); else w.null();
    w.key("tilt").strings(controller.tiltConfigurations);
    w.endObject();
}

void writeCoreConfig(json::Writer& w, const SystemCoreConfig& core) {
    w.beginObject();
    w.key("coreID").string(core.coreId);
    w.key("controllers").beginArray();
    for (const auto& port : core.controllers) {
        w.beginObject().key("port").number(static_cast<long long>(port.port)).key("configs").beginArray();
        for (const auto& config : port.configs) writeController(w, config);
        w.endArray().endObject();
    }
    w.endArray();
    w.key("exposedSettings").beginArray();
    for (const auto& setting : core.exposedSettings) writeSetting(w, setting);
    w.endArray();
    w.key("exposedAdvancedSettings").beginArray();
    for (const auto& setting : core.exposedAdvancedSettings) writeSetting(w, setting);
    w.endArray();
    w.key("defaultSettings").beginArray();
    for (const auto& variable : core.defaultSettings) writeVariable(w, variable);
    w.endArray();
    w.key("linkedSettings").beginArray();
    for (const auto& linked : core.linkedSettings) {
        w.beginObject().key("when");
        writeVariable(w, linked.when);
        w.key("set").beginArray();
        for (const auto& variable : linked.set) writeVariable(w, variable);
        w.endArray().endObject();
    }
    w.endArray();
    w.key("statesSupported").boolean(core.statesSupported);
    w.key("heavyStates").boolean(core.heavyStates);
    w.key("rumbleSupported").boolean(core.rumbleSupported);
    w.key("requiredBIOSFiles").strings(core.requiredBIOSFiles);
    w.key("regionalBIOSFiles").beginArray();
    for (const auto& bios : core.regionalBIOSFiles) {
        w.beginObject().key("region").string(bios.region).key("file").string(bios.file).endObject();
    }
    w.endArray();
    w.key("statesVersion").number(static_cast<long long>(core.statesVersion));
    w.key("supportsLibretroVFS").boolean(core.supportsLibretroVFS);
    w.key("skipDuplicateFrames").boolean(core.skipDuplicateFrames);
    w.key("supportedOnlyArchitectures");
    if (core.supportedOnlyArchitectures) w.strings(*core.supportedOnlyArchitectures); else w.null();
    w.key("supportsMicrophone").boolean(core.supportsMicrophone);
    w.endObject();
}

void writeSystem(json::Writer& w, const GameSystem& system) {
    w.beginObject();
    w.key("id").string(system.id);
    w.key("dbName").string(system.dbName);
    w.key("folder").string(system.folder);
    w.key("romFolder").string(system.romFolder);
    w.key("libretroFullName").string(system.libretroFullName);
    w.key("title").string(system.title);
    w.key("shortTitle").string(system.shortTitle);
    w.key("uniqueExtensions").strings(system.uniqueExtensions);
    w.key("supportedExtensions").strings(system.extensions());
    w.key("hasMultiDiskSupport").boolean(system.hasMultiDiskSupport);
    w.key("fastForwardSupport").boolean(system.fastForwardSupport);
    w.key("hasTouchScreen").boolean(system.hasTouchScreen);
    const auto& scan = system.scanOptions;
    w.key("scanOptions").beginObject()
        .key("scanByFilename").boolean(scan.scanByFilename)
        .key("scanByUniqueExtension").boolean(scan.scanByUniqueExtension)
        .key("scanByPathAndFilename").boolean(scan.scanByPathAndFilename)
        .key("scanByPathAndSupportedExtensions").boolean(scan.scanByPathAndSupportedExtensions)
        .key("scanBySimilarSerial").boolean(scan.scanBySimilarSerial)
        .endObject();
    w.key("cores").beginArray();
    for (const auto& core : system.cores) writeCoreConfig(w, core);
    w.endArray();
    w.endObject();
}

} // namespace

std::vector<const GameSystem*> visibleSystems() {
    std::vector<const GameSystem*> result;
    for (const auto& system : allSystems()) {
        if (!isHidden(system)) result.push_back(&system);
    }
    return result;
}

const GameSystem* findSystemById(const std::string& id) {
    for (const auto& system : allSystems()) {
        if (system.id == id) return &system;
    }
    return nullptr;
}

const GameSystem* findSystemByDbName(const std::string& dbName) {
    for (const auto& system : allSystems()) {
        if (system.dbName == dbName) return &system;
    }
    return nullptr;
}

const Core* findCore(const std::string& id) {
    for (const auto& core : cores()) {
        if (core.id == id) return &core;
    }
    return nullptr;
}

const GameSystem* findByUniqueExtension(const std::string& extension) {
    std::string wanted = lowercase(extension);
    const GameSystem* found = nullptr;
    // The last system listing an extension wins, as in the original map.
    for (const auto* system : visibleSystems()) {
        for (const auto& unique : system->uniqueExtensions) {
            if (lowercase(unique) == wanted) found = system;
        }
    }
    return found;
}

std::vector<std::string> supportedExtensions() {
    std::vector<std::string> result;
    for (const auto* system : visibleSystems()) {
        const auto& extensions = system->extensions();
        result.insert(result.end(), extensions.begin(), extensions.end());
    }
    return result;
}

std::vector<const GameSystem*> systemsForCore(const std::string& coreId) {
    std::vector<const GameSystem*> result;
    for (const auto* system : visibleSystems()) {
        bool runs = std::any_of(system->cores.begin(), system->cores.end(), [&](const SystemCoreConfig& core) {
            return core.coreId == coreId;
        });
        if (runs) result.push_back(system);
    }
    return result;
}

std::vector<const Core*> visibleCores() {
    std::vector<const Core*> result;
    for (const auto& core : cores()) {
        if (!systemsForCore(core.id).empty()) result.push_back(&core);
    }
    return result;
}

std::string toJson() {
    json::Writer w;
    w.beginObject();
    w.key("systems").beginArray();
    for (const auto& system : allSystems()) writeSystem(w, system);
    w.endArray();
    w.key("cores").beginArray();
    for (const auto& core : cores()) {
        w.beginObject()
            .key("id").string(core.id)
            .key("coreName").string(core.coreName)
            .key("displayName").string(core.displayName)
            .key("libretroFileName").string(core.libretroFileName)
            .endObject();
    }
    w.endArray();
    w.key("hidden").strings(hiddenSystems());
    w.endObject();
    return w.str();
}

} // namespace lemuroid::catalog
