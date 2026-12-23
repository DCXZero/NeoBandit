// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Lemuroid by Filippo Scognamiglio (SavesManager.kt, StatesManager.kt).

#include "saves.h"
#include "../util/ascii.h"

#include <algorithm>
#include <cstdio>

#include "../util/files.h"
#include "../util/json.h"
#include "../util/jsonreader.h"

namespace lemuroid::saves {

namespace {

constexpr int64_t MEDIUM_STATE_BYTES = 5LL * 1024 * 1024;
constexpr int64_t LARGE_STATE_BYTES = 20LL * 1024 * 1024;

}

std::string romStem(const std::string& romFileName) {
    auto dot = romFileName.rfind('.');
    return dot == std::string::npos ? romFileName : romFileName.substr(0, dot);
}

std::string saveRamName(const std::string& romFileName) {
    return romStem(romFileName) + ".srm";
}

std::string savName(const std::string& romFileName) {
    return romStem(romFileName) + ".sav";
}

std::string autoSaveName(const std::string& romFileName) {
    return romStem(romFileName) + ".state.auto";
}

std::string slotName(const std::string& romFileName, int slot) {
    return romStem(romFileName) + ".state" + std::to_string(slot + 1);
}

std::string backupName(const std::string& fileName, int index) {
    return fileName + AUTO_BACKUP_SUFFIX + std::to_string(index);
}

std::string metadataName(const std::string& stateFileName) {
    return stateFileName + ".metadata";
}

std::string previewSlotName(const std::string& romFileName, int previewSlot) {
    return previewSlot == 0 ? autoSaveName(romFileName) : slotName(romFileName, previewSlot - 1);
}

std::vector<std::string> allStateNames(const std::string& romFileName) {
    std::vector<std::string> names = {autoSaveName(romFileName)};
    for (int i = 1; i <= MAX_AUTOSAVE_BACKUPS; i++) names.push_back(backupName(autoSaveName(romFileName), i));
    for (int i = 0; i < MAX_STATES; i++) names.push_back(slotName(romFileName, i));
    return names;
}

std::vector<std::string> retroArchStateNames(const std::string& romFileName) {
    std::vector<std::string> names = {autoSaveName(romFileName)};
    for (int i = 0; i < MAX_STATES; i++) names.push_back(slotName(romFileName, i));
    return names;
}

std::optional<std::string> stateStem(const std::string& fileName) {
    std::string name = fileName;
    const std::string metadata = ".metadata";
    if (name.size() >= metadata.size() && name.compare(name.size() - metadata.size(), metadata.size(), metadata) == 0) {
        name.resize(name.size() - metadata.size());
    }
    // \.state(\d|\.auto)$
    const std::string state = ".state";
    const std::string autoState = ".state.auto";
    if (name.size() >= autoState.size() && name.compare(name.size() - autoState.size(), autoState.size(), autoState) == 0) {
        return name.substr(0, name.size() - autoState.size());
    }
    if (name.size() >= state.size() + 1 && ascii::isDigit(name.back()) &&
        name.compare(name.size() - state.size() - 1, state.size(), state) == 0) {
        return name.substr(0, name.size() - state.size() - 1);
    }
    return std::nullopt;
}

int backupsToKeep(int64_t stateFileSize) {
    if (stateFileSize <= MEDIUM_STATE_BYTES) return MAX_AUTOSAVE_BACKUPS;
    if (stateFileSize <= LARGE_STATE_BYTES) return 1;
    return 0;
}

std::vector<Operation> stateBackupPlan(const std::string& fileName, int keep, const std::set<std::string>& existing) {
    std::vector<Operation> plan;
    if (keep <= 0) return plan;
    keep = std::min(keep, MAX_AUTOSAVE_BACKUPS);
    std::vector<std::string> files = {fileName};
    for (int i = 1; i <= MAX_AUTOSAVE_BACKUPS; i++) files.push_back(backupName(fileName, i));

    // Moving onto an existing name would give "name (1)": the ones pushed out go first.
    for (int index = keep; index <= MAX_AUTOSAVE_BACKUPS; index++) {
        const auto& name = files[index];
        if (existing.count(name)) plan.push_back({Operation::Kind::Delete, name, {}});
        if (existing.count(metadataName(name))) plan.push_back({Operation::Kind::Delete, metadataName(name), {}});
    }
    for (int index = keep - 1; index >= 0; index--) {
        const auto& from = files[index];
        const auto& to = files[index + 1];
        if (existing.count(from)) plan.push_back({Operation::Kind::Move, from, to});
        if (existing.count(metadataName(from))) plan.push_back({Operation::Kind::Move, metadataName(from), metadataName(to)});
    }
    return plan;
}

std::vector<Operation> saveBackupPlan(const std::string& fileName, const std::set<std::string>& existing) {
    std::vector<Operation> plan;
    if (existing.count(backupName(fileName, MAX_SAVE_BACKUPS))) {
        plan.push_back({Operation::Kind::Delete, backupName(fileName, MAX_SAVE_BACKUPS), {}});
    }
    for (int index = MAX_SAVE_BACKUPS - 1; index >= 1; index--) {
        auto from = backupName(fileName, index);
        if (existing.count(from)) plan.push_back({Operation::Kind::Move, from, backupName(fileName, index + 1)});
    }
    return plan;
}

bool isBlank(const uint8_t* data, size_t size) {
    for (size_t i = 1; i < size; i++) {
        if (data[i] != data[0]) return false;
    }
    return true;
}

bool shouldKeepSaveBackup(const uint8_t* current, size_t currentSize, const uint8_t* next, size_t nextSize, bool keepBackup) {
    return currentSize > 0 && !isBlank(current, currentSize) && (keepBackup || isBlank(next, nextSize));
}

bool fallbackWins(std::optional<int64_t> folderTime, int64_t fallbackTime) {
    return !folderTime || *folderTime <= fallbackTime + SYNC_TOLERANCE_MS;
}

bool isCurrent(int64_t time, int64_t otherTime) {
    return time + SYNC_TOLERANCE_MS >= otherTime;
}

std::optional<int> backupToUse(int failedStarts) {
    if (failedStarts < FAILURES_BEFORE_BACKUP) return std::nullopt;
    int index = failedStarts - FAILURES_BEFORE_BACKUP + 1;
    return index <= MAX_AUTOSAVE_BACKUPS ? index : 0;
}

std::string encodeMetadata(const StateMetadata& metadata) {
    json::Writer w;
    w.beginObject();
    if (metadata.diskIndex != 0) w.key("diskIndex").number(static_cast<long long>(metadata.diskIndex));
    if (metadata.version != 0) w.key("version").number(static_cast<long long>(metadata.version));
    if (metadata.coreName) w.key("coreName").string(*metadata.coreName);
    if (metadata.saveCrc) w.key("saveCrc").string(*metadata.saveCrc);
    w.endObject();
    return w.str();
}

StateMetadata decodeMetadata(const std::string& text) {
    auto value = json::parse(text);
    if (!value || value->type != json::Value::Type::Object) return {};
    StateMetadata result;
    for (const auto& [key, member] : value->members) {
        if (key == "diskIndex" || key == "version") {
            auto number = member.asInt();
            if (!number) return {};
            (key == "diskIndex" ? result.diskIndex : result.version) = *number;
        } else if (key == "coreName") {
            if (member.isNull()) {
                result.coreName.reset();
            } else if (member.type == json::Value::Type::String) {
                result.coreName = member.text;
            } else {
                return {};
            }
        } else if (key == "saveCrc" && member.type == json::Value::Type::String) {
            result.saveCrc = member.text;
        } else {
            return {}; // unknown fields: written by something else
        }
    }
    return result;
}

std::string saveCrc(const uint8_t* save, size_t size) {
    char text[9];
    std::snprintf(text, sizeof text, "%08x", unsigned(files::crc32(0, save, size)));
    return text;
}

bool saveReplacesAutoSave(const std::optional<std::string>& autoSaveCrc, const uint8_t* save, size_t size,
                          int64_t saveTime, int64_t autoSaveTime) {
    constexpr int64_t TOLERANCE_MS = 30'000;
    if (size == 0) return false;
    if (autoSaveCrc) return *autoSaveCrc != saveCrc(save, size);
    return saveTime > autoSaveTime + TOLERANCE_MS;
}

std::optional<std::string> coreSavesInMainFolder(const std::string& coreId) {
    if (coreId == "FBNEO") return std::string();
    if (coreId == "MAME2003PLUS") return std::string("mame");
    return std::nullopt;
}

std::optional<ShaderCache> shaderCache(const std::string& coreId) {
    if (coreId == "CITRA") return ShaderCache{"citra_use_disk_shader_cache", "Azahar/shaders"};
    return std::nullopt;
}

} // namespace lemuroid::saves
