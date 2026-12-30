// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "session.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <set>
#include <stdexcept>
#include <utility>

#include "bios/bios.h"
#include "coreoptions/coreoptions.h"
#include "environment.h"
#include "libretro.h"
#include "libretrodroid.h"
#include "platform_sdl.h"
#include "saves/saves.h"
#include "saves/statefiles.h"
#include "screenslayout.h"
#include "translate.h"
#include "util/files.h"

namespace saves = lemuroid::saves;
namespace files = lemuroid::files;
namespace video = lemuroid::video;
using libretrodroid::LibretroDroid;
using libretrodroid::ShaderManager;
using std::chrono::steady_clock;

namespace app {

namespace {

constexpr auto BATTERY_SAVE_INTERVAL = std::chrono::seconds(10);
constexpr auto STABLE_START = std::chrono::seconds(10);
constexpr int RESTORE_ATTEMPTS = 10, FRAMES_BETWEEN_ATTEMPTS = 12;

LibretroDroid& engine() { return LibretroDroid::getInstance(); }

/** Takes what the engine allocated. */
std::vector<uint8_t> takeBytes(std::pair<int8_t*, size_t> bytes) {
    std::unique_ptr<int8_t[]> owner(bytes.first);
    if (bytes.first == nullptr) return {};
    const auto* start = reinterpret_cast<const uint8_t*>(bytes.first);
    return {start, start + bytes.second};
}

/** As the system writes it: Windows cores look for backslashes. */
std::string native(const std::string& path) {
    std::error_code error;
    auto absolute = std::filesystem::absolute(files::pathOf(path), error);
    if (error) return path;
    const auto text = absolute.make_preferred().u8string();
    return {text.begin(), text.end()};
}

ShaderManager::Config shaderConfig(const std::string& systemId, const VideoFilter& filter) {
    using Type = ShaderManager::Type;
    const bool hd = filter.id == "hd";
    const auto choice = video::chooseShader(systemId, hd, filter.hdQuality, hd ? "auto" : filter.id, true);
    std::unordered_map<std::string, std::string> params;
    auto upscaler = [&](bool newer) {
        params["BLEND_MIN_CONTRAST_EDGE"] = std::to_string(choice.blendMinContrastEdge);
        params["BLEND_MAX_CONTRAST_EDGE"] = std::to_string(choice.blendMaxContrastEdge);
        params["BLEND_MAX_SHARPNESS"] = std::to_string(choice.blendMaxSharpness);
        // The rest as in the Android app (ShaderConfig.kt).
        params["STATIC_BLEND_SHARPNESS"] = newer ? "0.75" : "0.5";
        if (newer) {
            params["HARD_EDGES_SEARCH_MAX_ERROR"] = std::to_string(choice.hardEdgesSearchMaxError);
            params["SOFT_EDGES_SHARPENING_AMOUNT"] = "1.0";
        } else {
            params["EDGE_USE_FAST_LUMA"] = "1";
            params["EDGE_MIN_VALUE"] = "0.05";
        }
    };
    switch (choice.shader) {
        case video::Shader::CRT: return {Type::SHADER_CRT, {{"CONSOLE_SIZES", video::consoleSizes(systemId)}}};
        case video::Shader::LCD: return {Type::SHADER_LCD, {{"CONSOLE_SIZES", video::consoleSizes(systemId)}}};
        case video::Shader::Sharp: return {Type::SHADER_SHARP, {}};
        case video::Shader::Scale2x: return {Type::SHADER_SCALE2X, {}};
        case video::Shader::CUT: upscaler(false); return {Type::SHADER_UPSCALE_CUT, params};
        case video::Shader::CUT2: upscaler(true); return {Type::SHADER_UPSCALE_CUT2, params};
        case video::Shader::CUT3: upscaler(true); return {Type::SHADER_UPSCALE_CUT3, params};
        case video::Shader::Default: break;
    }
    return {Type::SHADER_DEFAULT, {}};
}

void run(const std::string& folder, const std::vector<saves::Operation>& plan) {
    for (const auto& operation : plan) {
        const auto from = files::join(folder, operation.from);
        if (operation.kind == saves::Operation::Kind::Delete) {
            files::remove(from);
        } else {
            std::error_code error;
            std::filesystem::rename(files::pathOf(from), files::pathOf(files::join(folder, operation.to)), error);
        }
    }
}

std::set<std::string> namesIn(const std::string& folder) {
    const auto names = fileNames(folder);
    return {names.begin(), names.end()};
}

} // namespace

Session::Session(GameFile game, const DataFolder& data, const std::string& coresFolder,
                 const std::vector<lemuroid::coreoptions::StoredValue>& choices,
                 const std::vector<lemuroid::catalog::CoreVariable>& extraOptions, const VideoFilter& filter,
                 const AutoSave& autoSave, bool fromStart, float refreshRate, const PrepareGraphics& prepareGraphics)
        : file(std::move(game)), data(data), savesFolder(data.saves(file.system->folder)),
          statesFolder(data.states(file.system->folder)), autoSave(autoSave), fromStart(fromStart) {
    const auto missing = lemuroid::bios::missingBiosFiles(*file.config, file.title(), data.bios());
    if (!missing.empty()) {
        std::string list;
        for (const auto& name : missing) list += "\n    " + name;
        throw std::runtime_error(tls("This game needs BIOS files:") + list + "\n\n" + tls("Put them in") + '\n' + native(data.bios()));
    }
    try {
        startCore(coresFolder, choices, extraOptions, filter, refreshRate, prepareGraphics);
    } catch (const std::exception& error) {
        engine().destroy();
        startIsGood();
        logLine(std::string("The game didn't start: ") + error.what());
        // The core gives no reason when it can't read the game.
        const std::string reason = error.what();
        throw std::runtime_error(tls("This game couldn't be started:") + '\n' + file.fileName + (reason == "Cannot load game" ? "" : "\n\n" + reason));
    }
}

void Session::startCore(const std::string& coresFolder,
                        const std::vector<lemuroid::coreoptions::StoredValue>& choices,
                        const std::vector<lemuroid::catalog::CoreVariable>& extraOptions, const VideoFilter& filter,
                        float refreshRate, const PrepareGraphics& prepareGraphics) {
    const auto corePath = files::join(coresFolder, coreFileName(*file.core));
    if (!files::exists(corePath)) throw std::runtime_error(tl("The core is missing: %1").arg(QString::fromStdString(native(corePath))).toStdString());
    logLine("Game: " + file.fileName + " (" + file.system->id + ", " + file.core->coreName + ")");

    std::vector<Variable> variables;
    for (const auto& option : lemuroid::coreoptions::optionsForCore(*file.config, choices, file.fileName)) {
        const bool automatic = option.value == lemuroid::coreoptions::SCREENS_LAYOUT_AUTO;
        variables.push_back({option.key, automatic ? std::string(sideBySide(option.key)) : option.value, ""});
    }
    const auto layout = std::ranges::find(variables, "melonds_screen_layout1", &Variable::key);
    if (layout != variables.end()) variables.push_back({"melonds_screen_layout2", std::string(otherLayout(layout->value)), ""});
    for (const auto& option : extraOptions) variables.push_back({option.key, option.value, ""});
    // Turned off while a game was using it.
    if (const auto cache = saves::shaderCache(file.config->coreId)) {
        const bool off = std::ranges::any_of(variables, [&](const auto& variable) { return variable.key == cache->option && variable.value == "disabled"; });
        std::error_code error;
        if (off) std::filesystem::remove_all(files::pathOf(data.shaderCache(file.config->coreId)), error);
    }
    // Cores with their own save files: arcade ones share the saves folder with the others.
    const auto own = saves::coreSavesInMainFolder(file.config->coreId);
    const auto coreSaves = own ? data.saves(*own) : data.saves("cores");

    // PPSSPP's own files (fixes for games, fonts) come with the app, beside the cores. It uses no BIOS.
    const bool ownFiles = file.config->coreId == "PPSSPP" && files::exists(files::join(coresFolder, "PPSSPP/compat.ini"));
    const auto systemFolder = ownFiles ? coresFolder : data.bios();

    // Before anything of the core runs: a start that crashes is noticed by the next one.
    prepareAutoSave();

    libretrodroid::ImmersiveMode::Config immersive;
    // As on Android: slower, so that flashes don't fill the screen.
    immersive.blendFactor = 0.05f;
    engine().create(3, native(corePath), native(systemFolder), native(coreSaves), variables,
                    shaderConfig(file.system->id, filter), refreshRate, false, false, file.config->supportsMicrophone,
                    file.config->skipDuplicateFrames, immersive, "en");
    // The player turns it on.
    engine().setImmersiveMode(false);
    engine().loadGameFromPath(native(file.path));
    loadBatterySave();
    const auto [width, height] = prepareGraphics();
    engine().onSurfaceCreated();
    engine().onSurfaceChanged(unsigned(width), unsigned(height));
    controllerTypes = ControllerTypes(*file.system, file.title(), file.path, choices);
    applyControllers();
    started = lastBatteryCheck = steady_clock::now();
    engine().resume();
}

Session::~Session() {
    try {
        if (frames > 0) {
            writeBatterySave();
            if (autoSave.onExit) writeAutoSave(true);
        }
        finishWriting();
        startIsGood();
    } catch (const std::exception& problem) {
        // Out of memory, or of disk.
        logLine(std::string("The game wasn't saved: ") + problem.what());
    }
    engine().pause();
    engine().destroy();
    logLine("Game closed");
}

/** Tells the core. Where all of a port's are the same one for it, only the touch controls change. */
void Session::applyControllers() {
    const auto offered = engine().getControllers();
    for (const auto& [port, wanted] : controllerTypes.types()) {
        if (port < 0 || size_t(port) >= offered.size()) continue;
        for (const auto& type : offered[size_t(port)]) {
            if ((wanted->libretroId && int(type.id) == *wanted->libretroId) ||
                (wanted->libretroDescriptor && type.description == *wanted->libretroDescriptor)) {
                engine().setControllerType(unsigned(port), type.id);
                logLine("Controller " + std::to_string(port + 1) + ": " + type.description);
                break;
            }
        }
    }
    // PicoDrive (32X) has it as an option: without it X, Y, Z and Mode do nothing.
    if (file.core->id == "PICODRIVE") {
        for (const auto& [port, wanted] : controllerTypes.types()) {
            if (port > 1) continue;
            engine().updateVariable({"picodrive_input" + std::to_string(port + 1), wanted->name == "default_6" ? "6 button pad" : "3 button pad", ""});
        }
    }
}

bool Session::chooseController(const std::string& key, const std::string& name) {
    if (!controllerTypes.choose(key, name)) return false;
    applyControllers();
    return true;
}

void Session::step() {
    if (!pendingState.empty() && frames > 0 && frames % FRAMES_BETWEEN_ATTEMPTS == 1) restoreAutoSave();
    engine().step();
    frames++;
    const auto now = steady_clock::now();
    if (startWatched && now - started > STABLE_START) startIsGood();
    if (now - lastBatteryCheck > BATTERY_SAVE_INTERVAL) {
        lastBatteryCheck = now;
        writeBatterySave();
    }
    // Pauses don't count.
    if (lastStep != steady_clock::time_point()) sinceAutoSave += std::min<steady_clock::duration>(now - lastStep, std::chrono::seconds(1));
    lastStep = now;
    if (autoSave.every > 0 && sinceAutoSave >= std::chrono::minutes(autoSave.every)) {
        sinceAutoSave = {};
        writeBatterySave();
        writeAutoSave(false);
    }
}

void Session::pause() {
    // The user may be about to turn the computer off.
    writeBatterySave();
    engine().pause();
}

void Session::resume() { engine().resume(); }

void Session::setFilter(const VideoFilter& filter) { engine().setShaderConfig(shaderConfig(file.system->id, filter)); }

void Session::warn(const std::string& text) {
    logLine(text);
    message = {"warning", text, true};
}

Notice Session::takeMessage() { return std::exchange(message, {}); }

bool Session::changeDisk(int disk) {
    if (disk < 0 || disk >= engine().availableDisks()) return false;
    engine().changeDisk(unsigned(disk));
    return true;
}

// Battery save

void Session::loadBatterySave() {
    const auto name = files::exists(files::join(savesFolder, saves::saveRamName(file.fileName)))
            ? saves::saveRamName(file.fileName) : saves::savName(file.fileName);
    if (auto save = readFile(files::join(savesFolder, name)); save && !save->empty()) {
        engine().unserializeSRAM(reinterpret_cast<int8_t*>(save->data()), save->size());
        batterySave = std::move(*save);
        return;
    }
    // Nothing to write until the game changes it.
    batterySave = takeBytes(engine().serializeSRAM());
}

void Session::writeBatterySave() {
    auto save = takeBytes(engine().serializeSRAM());
    if (save.empty() || save == batterySave) return;
    const auto name = saves::saveRamName(file.fileName);
    const auto path = files::join(savesFolder, name);
    if (const auto current = readFile(path);
        current && saves::shouldKeepSaveBackup(current->data(), current->size(), save.data(), save.size(), !batteryBackupKept)) {
        run(savesFolder, saves::saveBackupPlan(name, namesIn(savesFolder)));
        writeFile(files::join(savesFolder, saves::backupName(name, 1)), current->data(), current->size());
        batteryBackupKept = true;
    }
    if (writeFile(path, save.data(), save.size())) batterySave = std::move(save);
    else warn(tls("Game save couldn't be written"));
}

// Save states

std::function<bool()> Session::takeState(const std::string& name) {
    auto state = takeBytes(engine().serializeState());
    if (state.empty()) return {};
    auto metadata = saves::encodeMetadata({
        .diskIndex = engine().currentDisk(), .version = file.config->statesVersion, .coreName = file.core->coreName,
        .saveCrc = batterySave.empty() ? std::nullopt : std::optional(saves::saveCrc(batterySave.data(), batterySave.size())),
    });
    return [state = std::move(state), metadata = std::move(metadata), folder = statesFolder, name] {
        const auto encoded = lemuroid::statefiles::encodeRzip(state.data(), state.size());
        return writeFile(files::join(folder, name), encoded.data(), encoded.size()) &&
               writeFile(files::join(folder, saves::metadataName(name)), metadata.data(), metadata.size());
    };
}

std::optional<std::vector<uint8_t>> Session::readState(const std::string& name, int& disk) {
    const auto bytes = readFile(files::join(statesFolder, name));
    if (!bytes) return std::nullopt;
    disk = 0;
    if (const auto text = readFile(files::join(statesFolder, saves::metadataName(name)))) {
        const auto metadata = saves::decodeMetadata(std::string(text->begin(), text->end()));
        // Another core's, or an older version's: loading it could crash the game.
        if (metadata.coreName && *metadata.coreName != file.core->coreName) return std::nullopt;
        if (metadata.version != file.config->statesVersion) return std::nullopt;
        disk = metadata.diskIndex;
    }
    auto state = lemuroid::statefiles::decode(bytes->data(), bytes->size());
    if (state && state->empty()) return std::nullopt;
    return state;
}

bool Session::restore(std::vector<uint8_t>& state, int disk) {
    if (file.system->hasMultiDiskSupport && engine().availableDisks() > 1 && engine().currentDisk() != disk) {
        engine().changeDisk(unsigned(disk));
    }
    return engine().unserializeState(reinterpret_cast<int8_t*>(state.data()), state.size());
}

bool Session::saveState(int slot) {
    if (!file.config->statesSupported) return false;
    const auto write = takeState(saves::slotName(file.fileName, slot));
    return write && write();
}

bool Session::loadState(int slot) {
    finishWriting();
    int disk = 0;
    auto name = slot < 0 ? saves::autoSaveName(file.fileName) : saves::slotName(file.fileName, slot);
    if (const int before = sessionsBefore(slot)) name = saves::backupName(name, before);
    auto state = readState(name, disk);
    if (!state || !restore(*state, disk)) return false;
    // The autosave no longer matters: the user chose another point.
    pendingState.clear();
    return true;
}

// Autosave

void Session::prepareAutoSave() {
    if (!file.config->statesSupported) return;
    const auto name = saves::autoSaveName(file.fileName);
    if (!autoSave.onExit || fromStart) {
        // The game starts from the beginning: one written while playing doesn't take its place without a copy.
        autoSaveUnused = true;
        return;
    }
    // The game's own save isn't the one it had then: it was copied, imported or synced, or the app ended before it could
    // make an autosave. The autosave has the other one inside, which would take its place.
    const auto own = files::exists(files::join(savesFolder, saves::saveRamName(file.fileName))) ? saves::saveRamName(file.fileName) : saves::savName(file.fileName);
    const auto savePath = files::join(savesFolder, own);
    const auto kept = files::modifiedTimeMs(files::join(statesFolder, name));
    const auto save = kept > 0 ? readFile(savePath) : std::nullopt;
    std::optional<std::string> crc;
    if (const auto text = readFile(files::join(statesFolder, saves::metadataName(name)))) {
        crc = saves::decodeMetadata(std::string(text->begin(), text->end())).saveCrc;
    }
    if (save && saves::saveReplacesAutoSave(crc, save->data(), save->size(), files::modifiedTimeMs(savePath), kept)) {
        autoSaveUnused = true;
        warn(tls("Save and autosave don't match\nStarting from the save"));
        return;
    }
    const auto id = file.system->folder + "/" + file.fileName;

    // Starts of this same game that never got going: "<count> <game>".
    int failures = 0;
    if (const auto note = readFile(data.startFile())) {
        const std::string text(note->begin(), note->end());
        const auto space = text.find(' ');
        if (space != std::string::npos && text.substr(space + 1) == id) failures = std::atoi(text.c_str());
    }

    std::optional<std::vector<uint8_t>> state;
    const auto backup = saves::backupToUse(failures);
    if (!backup) {
        state = readState(name, pendingDisk);
        // Damaged, or an interrupted write left only backups.
        for (int i = 1; !state && i <= saves::MAX_AUTOSAVE_BACKUPS; i++) state = readState(saves::backupName(name, i), pendingDisk);
    } else if (*backup > 0) {
        state = readState(saves::backupName(name, *backup), pendingDisk);
    }
    autoSaveUnused = backup.has_value() || !state;
    if (backup) warn(state ? tls("Autosave kept crashing\nLoading an older one") : tls("Autosave kept crashing\nStarting without it"));
    if (state) {
        pendingState = std::move(*state);
        const auto text = std::to_string(failures + 1) + " " + id;
        startWatched = writeFile(data.startFile(), text.data(), text.size());
    }
}

void Session::startIsGood() {
    if (!startWatched) return;
    startWatched = false;
    files::remove(data.startFile());
}

void Session::restoreAutoSave() {
    if (restore(pendingState, pendingDisk)) {
        logLine("Autosave loaded");
        // An older one was already told.
        if (!autoSaveUnused) message = {"load", tls("Loaded autosave")};
        pendingState.clear();
    } else if (++restoreAttempts >= RESTORE_ATTEMPTS) {
        warn(tls("Autosave couldn't be loaded"));
        pendingState.clear();
        autoSaveUnused = true;
    }
}

void Session::keepAutoSave(bool whateverItsSize) {
    const auto name = saves::autoSaveName(file.fileName);
    const auto current = readFile(files::join(statesFolder, name));
    if (!current || !lemuroid::statefiles::isSoundState(current->data(), current->size())) return;
    const int keep = std::max(saves::backupsToKeep(int64_t(current->size())), whateverItsSize ? 1 : 0);
    if (keep == 0) return;
    run(statesFolder, saves::stateBackupPlan(name, keep, namesIn(statesFolder)));
    if (autoSaveKept) autoSaveKept(keep);
}

void Session::closeWithoutState() {
    autoSaved = nullptr;
    // One that never drew by itself is as it was.
    if (::Environment::getInstance().isUseHwAcceleration()) autoSave = {.onExit = false, .every = 0};
}

void Session::finishWriting() {
    if (writing.valid()) logLine(writing.get() ? "Autosave written" : "The autosave couldn't be written");
}

void Session::writeAutoSave(bool wait) {
    // Closed before the autosave was even loaded: it's still the newest.
    if (!file.config->statesSupported || !pendingState.empty()) return;
    finishWriting();
    auto write = takeState(saves::autoSaveName(file.fileName));
    if (!write) return logLine("The autosave couldn't be written");
    // Later ones of the same session replace this one's.
    if (!hasKeptAutoSave) keepAutoSave(autoSaveUnused);
    hasKeptAutoSave = true;
    writing = std::async(std::launch::async, std::move(write));
    if (autoSaved) autoSaved();
    if (wait) finishWriting();
}

} // namespace app
