// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <chrono>
#include <functional>
#include <future>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "controllertypes.h"
#include "coreoptions/coreoptions.h"
#include "datafolder.h"
#include "gamefile.h"
#include "notice.h"
#include "video/shaders.h"

namespace app {

/** Called once the core says what it draws with, before anything is drawn. Gives the screen's size. */
using PrepareGraphics = std::function<std::pair<int, int>()>;

/** What draws the game's picture. */
struct VideoFilter {
    /** "auto", "hd", "crt"... */
    std::string id = "hd";
    /** Only for "hd". */
    lemuroid::video::HdQuality hdQuality = lemuroid::video::HdQuality::Medium;

    bool operator==(const VideoFilter&) const = default;
};

/** When the game is saved to continue from there. */
struct AutoSave {
    /** Also whether the game continues from it when it starts. */
    bool onExit = true;
    /** Minutes of play; 0: never. */
    int every = 30;
};

/**
 * A running game: its core, battery save, save states and autosave. Files have the names and format
 * they have on Android. Everything runs on the thread that draws.
 */
class Session {
public:
    /** Starts the game. Throws, with a message for the user, if it can't. [fromStart]: not from its autosave. */
    Session(GameFile game, const DataFolder& data, const std::string& coresFolder,
            const std::vector<lemuroid::coreoptions::StoredValue>& choices,
            const std::vector<lemuroid::catalog::CoreVariable>& extraOptions, const VideoFilter& filter,
            const AutoSave& autoSave, bool fromStart, float refreshRate, const PrepareGraphics& prepareGraphics);
    /** Saves and unloads the game. */
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    /** Runs and draws a frame. */
    void step();

    void pause();
    void resume();

    void setFilter(const VideoFilter& filter);
    /** The core can't draw any more: it may not be able to save its state either. The battery save still is. */
    void closeWithoutState();
    void setAutoSave(const AutoSave& choice) { autoSave = choice; }
    bool saveState(int slot);
    /** [slot]: or AUTOSAVE, or an earlierAutoSave(). */
    bool loadState(int slot);
    static constexpr int AUTOSAVE = -1;
    /** The slot of the autosave from [sessions] before: from 1, up to MAX_AUTOSAVE_BACKUPS. */
    static constexpr int earlierAutoSave(int sessions) { return AUTOSAVE - sessions; }
    /** 0: it's a state or the autosave. */
    static constexpr int sessionsBefore(int slot) { return slot < AUTOSAVE ? AUTOSAVE - slot : 0; }
    const ControllerTypes::Types& controllers() const { return controllerTypes.types(); }
    /** The user chose another one; see ControllerTypes::choose. */
    bool chooseController(const std::string& key, const std::string& name);
    /** The game's own buttons, once an arcade core has said them. */
    void setSixButtons(std::optional<bool> six) {
        controllerTypes.setSixButtons(six);
        applyControllers();
    }
    /** From 0. False: there's no such disc. */
    bool changeDisk(int disk);
    /** Called with each autosave, while the game's picture is still there. */
    std::function<void()> autoSaved;
    /** Called before it, when the one it replaces becomes the first earlier one, of [keep]. */
    std::function<void(int keep)> autoSaveKept;

    const GameFile& game() const { return file; }
    /** Something to tell the user, once. */
    Notice takeMessage();

private:
    void startCore(const std::string& coresFolder,
                   const std::vector<lemuroid::coreoptions::StoredValue>& choices,
                   const std::vector<lemuroid::catalog::CoreVariable>& extraOptions, const VideoFilter& filter,
                   float refreshRate, const PrepareGraphics& prepareGraphics);
    void applyControllers();
    void loadBatterySave();
    void writeBatterySave();
    void prepareAutoSave();
    void restoreAutoSave();
    /** [wait]: until it's in its file. */
    void writeAutoSave(bool wait);
    void finishWriting();
    void startIsGood();
    /** The state's file and its information, ready to be written, from any thread; nothing if the core gives none. */
    std::function<bool()> takeState(const std::string& name);
    std::optional<std::vector<uint8_t>> readState(const std::string& name, int& disk);
    bool restore(std::vector<uint8_t>& state, int disk);
    void keepAutoSave(bool whateverItsSize);

    GameFile file;
    ControllerTypes controllerTypes;
    const DataFolder& data;
    std::string savesFolder, statesFolder;
    Notice message;
    void warn(const std::string& text);

    /** What the battery save's file holds, or held when the game started. */
    std::vector<uint8_t> batterySave;
    bool batteryBackupKept = false;
    std::chrono::steady_clock::time_point lastBatteryCheck, started;

    /** The autosave, until the core takes it: some refuse it during their first frames. */
    std::vector<uint8_t> pendingState;
    int pendingDisk = 0;
    int restoreAttempts = 0;
    /** This session's autosave can't replace the old one without a copy: it didn't load. */
    bool autoSaveUnused = false;
    bool startWatched = false;

    AutoSave autoSave;
    const bool fromStart;
    /** The one from before this session has its copy. */
    bool hasKeptAutoSave = false;
    /** Time played since the last one. */
    std::chrono::steady_clock::duration sinceAutoSave {};
    std::chrono::steady_clock::time_point lastStep;
    /** An autosave being compressed and written, on another thread. */
    std::future<bool> writing;
    unsigned frames = 0;
};

} // namespace app
