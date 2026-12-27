// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: JNI bridge for saves/ (Kotlin: lib.nativelib.NativeSaves).

#include <jni.h>

#include <set>

#include "jniutils.h"
#include "saves/coresaves.h"
#include "saves/importnames.h"
#include "saves/saves.h"
#include "saves/statefiles.h"

using namespace lemuroid;

namespace {

/** A copy of a byte array (for work that calls back into Java or takes long). */
std::vector<uint8_t> copyBytes(JNIEnv* env, jbyteArray array) {
    if (array == nullptr) return {};
    std::vector<uint8_t> result(static_cast<size_t>(env->GetArrayLength(array)));
    env->GetByteArrayRegion(array, 0, static_cast<jsize>(result.size()), reinterpret_cast<jbyte*>(result.data()));
    return result;
}

jbyteArray toJava(JNIEnv* env, const std::vector<uint8_t>& bytes) {
    jbyteArray result = env->NewByteArray(static_cast<jsize>(bytes.size()));
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    env->SetByteArrayRegion(result, 0, static_cast<jsize>(bytes.size()), reinterpret_cast<const jbyte*>(bytes.data()));
    return result;
}

std::set<std::string> stringSet(JNIEnv* env, jobjectArray array) {
    std::set<std::string> result;
    jsize count = env->GetArrayLength(array);
    for (jsize i = 0; i < count; i++) {
        auto text = static_cast<jstring>(env->GetObjectArrayElement(array, i));
        result.insert(jni::fromJava(env, text));
        env->DeleteLocalRef(text);
    }
    return result;
}

/** A plan as { kind ("delete"/"move"), from, to } triples. */
jobjectArray planToJava(JNIEnv* env, const std::vector<saves::Operation>& plan) {
    std::vector<std::optional<std::string>> flat;
    for (const auto& operation : plan) {
        flat.emplace_back(operation.kind == saves::Operation::Kind::Delete ? "delete" : "move");
        flat.emplace_back(operation.from);
        flat.emplace_back(operation.to);
    }
    return jni::optionalStringsToJava(env, flat);
}

}

#define SAVES(name) Java_com_swordfish_lemuroid_lib_nativelib_NativeSaves_##name

extern "C" {

/** { MAX_STATES, MAX_AUTOSAVE_BACKUPS, FAILURES_BEFORE_BACKUP }. */
JNIEXPORT jintArray JNICALL SAVES(nativeConstants)(JNIEnv* env, jclass) {
    jint values[3] = {saves::MAX_STATES, saves::MAX_AUTOSAVE_BACKUPS, saves::FAILURES_BEFORE_BACKUP};
    jintArray result = env->NewIntArray(3);
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    env->SetIntArrayRegion(result, 0, 3, values);
    return result;
}

JNIEXPORT jlong JNICALL SAVES(nativeSyncToleranceMs)(JNIEnv*, jclass) {
    return saves::SYNC_TOLERANCE_MS;
}

/** kind: 0 save RAM, 1 .sav, 2 autosave, 3 slot [slot], 4 preview slot [slot]. */
JNIEXPORT jstring JNICALL SAVES(nativeFileName)(JNIEnv* env, jclass, jint kind, jstring romFileName, jint slot) {
    auto rom = jni::fromJava(env, romFileName);
    switch (kind) {
        case 0: return jni::toJava(env, saves::saveRamName(rom));
        case 1: return jni::toJava(env, saves::savName(rom));
        case 2: return jni::toJava(env, saves::autoSaveName(rom));
        case 3: return jni::toJava(env, saves::slotName(rom, slot));
        default: return jni::toJava(env, saves::previewSlotName(rom, slot));
    }
}

JNIEXPORT jstring JNICALL SAVES(nativeBackupName)(JNIEnv* env, jclass, jstring fileName, jint index) {
    return jni::toJava(env, saves::backupName(jni::fromJava(env, fileName), index));
}

JNIEXPORT jstring JNICALL SAVES(nativeMetadataName)(JNIEnv* env, jclass, jstring fileName) {
    return jni::toJava(env, saves::metadataName(jni::fromJava(env, fileName)));
}

/** retroArchOnly: the autosave and slots; otherwise the autosave backups too. */
JNIEXPORT jobjectArray JNICALL SAVES(nativeStateNames)(JNIEnv* env, jclass, jstring romFileName, jboolean retroArchOnly) {
    auto rom = jni::fromJava(env, romFileName);
    return jni::stringsToJava(env, retroArchOnly ? saves::retroArchStateNames(rom) : saves::allStateNames(rom));
}

JNIEXPORT jstring JNICALL SAVES(nativeStateStem)(JNIEnv* env, jclass, jstring fileName) {
    auto stem = saves::stateStem(jni::fromJava(env, fileName));
    return stem ? jni::toJava(env, *stem) : nullptr;
}

JNIEXPORT jint JNICALL SAVES(nativeBackupsToKeep)(JNIEnv*, jclass, jlong size) {
    return saves::backupsToKeep(size);
}

JNIEXPORT jobjectArray JNICALL SAVES(nativeStateBackupPlan)(JNIEnv* env, jclass, jstring fileName, jint keep, jobjectArray existing) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return planToJava(env, saves::stateBackupPlan(jni::fromJava(env, fileName), keep, stringSet(env, existing)));
    });
}

JNIEXPORT jobjectArray JNICALL SAVES(nativeSaveBackupPlan)(JNIEnv* env, jclass, jstring fileName, jobjectArray existing) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return planToJava(env, saves::saveBackupPlan(jni::fromJava(env, fileName), stringSet(env, existing)));
    });
}

JNIEXPORT jboolean JNICALL SAVES(nativeShouldKeepSaveBackup)(JNIEnv* env, jclass, jbyteArray current, jbyteArray next, jboolean keepBackup) {
    return jni::guarded(env, JNI_FALSE, [&]() -> jboolean {
        auto currentBytes = copyBytes(env, current);
        auto nextBytes = copyBytes(env, next);
        return saves::shouldKeepSaveBackup(currentBytes.data(), currentBytes.size(), nextBytes.data(), nextBytes.size(),
                                           keepBackup == JNI_TRUE) ? JNI_TRUE : JNI_FALSE;
    });
}

JNIEXPORT jboolean JNICALL SAVES(nativeFallbackWins)(JNIEnv*, jclass, jboolean hasFolderTime, jlong folderTime, jlong fallbackTime) {
    std::optional<int64_t> folder;
    if (hasFolderTime == JNI_TRUE) folder = folderTime;
    return saves::fallbackWins(folder, fallbackTime) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL SAVES(nativeIsCurrent)(JNIEnv*, jclass, jlong time, jlong otherTime) {
    return saves::isCurrent(time, otherTime) ? JNI_TRUE : JNI_FALSE;
}

/** -1: the autosave itself. */
JNIEXPORT jint JNICALL SAVES(nativeBackupToUse)(JNIEnv*, jclass, jint failedStarts) {
    return saves::backupToUse(failedStarts).value_or(-1);
}

JNIEXPORT jstring JNICALL SAVES(nativeEncodeMetadata)(JNIEnv* env, jclass, jint diskIndex, jint version, jstring coreName, jstring saveCrc) {
    return jni::toJava(env, saves::encodeMetadata({diskIndex, version, jni::optionalFromJava(env, coreName), jni::optionalFromJava(env, saveCrc)}));
}

JNIEXPORT jstring JNICALL SAVES(nativeSaveCrc)(JNIEnv* env, jclass, jbyteArray save) {
    return jni::guarded(env, static_cast<jstring>(nullptr), [&]() -> jstring {
        auto data = copyBytes(env, save);
        return jni::toJava(env, saves::saveCrc(data.data(), data.size()));
    });
}

JNIEXPORT jboolean JNICALL SAVES(nativeSaveReplacesAutoSave)(JNIEnv* env, jclass, jstring autoSaveCrc, jbyteArray save, jlong saveTime, jlong autoSaveTime) {
    return jni::guarded(env, static_cast<jboolean>(JNI_FALSE), [&]() -> jboolean {
        auto data = copyBytes(env, save);
        return saves::saveReplacesAutoSave(jni::optionalFromJava(env, autoSaveCrc), data.data(), data.size(), saveTime, autoSaveTime) ? JNI_TRUE : JNI_FALSE;
    });
}

/** { diskIndex, version, coreName, saveCrc }. */
JNIEXPORT jobjectArray JNICALL SAVES(nativeDecodeMetadata)(JNIEnv* env, jclass, jstring json) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        auto metadata = saves::decodeMetadata(jni::fromJava(env, json));
        return jni::optionalStringsToJava(env, {std::to_string(metadata.diskIndex), std::to_string(metadata.version), metadata.coreName, metadata.saveCrc});
    });
}

JNIEXPORT jbyteArray JNICALL SAVES(nativeEncodeRzip)(JNIEnv* env, jclass, jbyteArray state) {
    return jni::guarded(env, static_cast<jbyteArray>(nullptr), [&]() -> jbyteArray {
        auto input = copyBytes(env, state);
        auto encoded = statefiles::encodeRzip(input.data(), input.size());
        if (encoded.empty()) return nullptr;
        return toJava(env, encoded);
    });
}

JNIEXPORT jbyteArray JNICALL SAVES(nativeDecodeState)(JNIEnv* env, jclass, jbyteArray data) {
    return jni::guarded(env, static_cast<jbyteArray>(nullptr), [&]() -> jbyteArray {
        auto input = copyBytes(env, data);
        auto decoded = statefiles::decode(input.data(), input.size());
        if (!decoded) return nullptr;
        return toJava(env, *decoded);
    });
}

JNIEXPORT jboolean JNICALL SAVES(nativeIsSoundState)(JNIEnv* env, jclass, jbyteArray data) {
    return jni::guarded(env, JNI_FALSE, [&]() -> jboolean {
        auto input = copyBytes(env, data);
        return statefiles::isSoundState(input.data(), input.size()) ? JNI_TRUE : JNI_FALSE;
    });
}

JNIEXPORT jstring JNICALL SAVES(nativeCoreSavesInMainFolder)(JNIEnv* env, jclass, jstring coreId) {
    auto folder = saves::coreSavesInMainFolder(jni::fromJava(env, coreId));
    return folder ? jni::toJava(env, *folder) : nullptr;
}

JNIEXPORT jobjectArray JNICALL SAVES(nativeShaderCache)(JNIEnv* env, jclass, jstring coreId) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        auto cache = saves::shaderCache(jni::fromJava(env, coreId));
        return cache ? jni::stringsToJava(env, {cache->option, cache->folder}) : nullptr;
    });
}

JNIEXPORT jstring JNICALL SAVES(nativeOwnedRoot)(JNIEnv* env, jclass, jstring coreId) {
    auto root = coresaves::ownedRoot(jni::fromJava(env, coreId));
    return root ? jni::toJava(env, *root) : nullptr;
}

JNIEXPORT jboolean JNICALL SAVES(nativeInScope)(JNIEnv* env, jclass, jstring path, jstring owned) {
    return coresaves::inScope(jni::fromJava(env, path), jni::optionalFromJava(env, owned)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL SAVES(nativeIsCoreSaveFolder)(JNIEnv* env, jclass, jstring path) {
    return coresaves::isCoreSaveFolder(jni::fromJava(env, path)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL SAVES(nativeIsCoreSave)(JNIEnv* env, jclass, jstring path, jlong size) {
    return coresaves::isCoreSave(jni::fromJava(env, path), size) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL SAVES(nativeIsFileOrBackup)(JNIEnv* env, jclass, jstring name, jstring file) {
    return coresaves::isFileOrBackup(jni::fromJava(env, name), jni::fromJava(env, file)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL SAVES(nativeCoreBackupsToKeep)(JNIEnv*, jclass, jlong size) {
    return coresaves::backupsToKeep(size);
}

JNIEXPORT jlong JNICALL SAVES(nativeCoreSaveMaxBytes)(JNIEnv*, jclass) {
    return coresaves::MAX_FILE_BYTES;
}

JNIEXPORT jstring JNICALL SAVES(nativeCoreSavesBackupFolder)(JNIEnv* env, jclass) {
    return jni::toJava(env, std::string(coresaves::BACKUP_FOLDER));
}

/** 0: a battery save, 1: a state, -1: can't be used. */
JNIEXPORT jint JNICALL SAVES(nativeImportKind)(JNIEnv* env, jclass, jstring fileName) {
    const auto kind = saves::importKind(jni::fromJava(env, fileName));
    return kind ? static_cast<jint>(*kind) : -1;
}

JNIEXPORT jboolean JNICALL SAVES(nativeIsSavesFolder)(JNIEnv* env, jclass, jstring name) {
    return saves::isSavesFolder(jni::fromJava(env, name)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL SAVES(nativeImportStem)(JNIEnv* env, jclass, jstring fileName) {
    return jni::toJava(env, saves::importStem(jni::fromJava(env, fileName)));
}

JNIEXPORT jstring JNICALL SAVES(nativeImportSystem)(JNIEnv* env, jclass, jstring folderName, jstring fileName) {
    return jni::toJava(env, saves::importSystem(jni::fromJava(env, folderName), jni::fromJava(env, fileName)));
}

/** [romFileName] null: no game matched. */
JNIEXPORT jstring JNICALL SAVES(nativeImportedName)(JNIEnv* env, jclass, jstring fileName, jstring romFileName) {
    return jni::toJava(env, saves::importedName(jni::fromJava(env, fileName), jni::fromJava(env, romFileName)));
}

/** The game (its place in [romFileNames]) of each save; -1: none. [systems]: the consoles' folders, null when unknown. */
JNIEXPORT jintArray JNICALL SAVES(nativeMatchSaves)(JNIEnv* env, jclass, jobjectArray stems, jobjectArray systems, jobjectArray romFileNames,
                                                    jobjectArray titles, jobjectArray gameSystems) {
    return jni::guarded(env, static_cast<jintArray>(nullptr), [&]() -> jintArray {
        const auto roms = jni::stringsFromJava(env, romFileNames);
        const auto names = jni::stringsFromJava(env, titles);
        const auto folders = jni::stringsFromJava(env, gameSystems);
        std::vector<saves::SaveMatcher::Game> games;
        for (size_t i = 0; i < roms.size(); i++) games.push_back({roms[i], names.at(i), folders.at(i), static_cast<int>(i)});
        const saves::SaveMatcher matcher(games);

        const auto saveStems = jni::stringsFromJava(env, stems);
        const auto saveSystems = jni::stringsFromJava(env, systems);
        std::vector<int> result;
        for (size_t i = 0; i < saveStems.size(); i++) {
            const auto& system = saveSystems.at(i);
            const auto* game = matcher.find(saveStems[i], system.empty() ? std::nullopt : std::optional(system));
            result.push_back(game != nullptr ? game->index : -1);
        }
        return jni::intsToJava(env, result);
    });
}

}
