// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for cheats/ (Kotlin: lib.nativelib.NativeCheats).

#include <jni.h>

#include <memory>
#include <mutex>

#include "jniutils.h"
#include "cheats/cheats.h"

using namespace lemuroid;

namespace {

/** Cheats as { description, code, flags } triples; flags: "c" custom, "p" pinned. */
std::vector<cheats::Cheat> cheatsFromJava(JNIEnv* env, jobjectArray flat) {
    auto values = jni::stringsFromJava(env, flat);
    std::vector<cheats::Cheat> result;
    for (size_t i = 0; i + 2 < values.size(); i += 3) {
        result.push_back(cheats::Cheat{
            .description = values[i],
            .code = values[i + 1],
            .custom = values[i + 2].find('c') != std::string::npos,
            .pinned = values[i + 2].find('p') != std::string::npos,
        });
    }
    return result;
}

jobjectArray cheatsToJava(JNIEnv* env, const std::vector<cheats::Cheat>& list) {
    std::vector<std::string> flat;
    flat.reserve(list.size() * 3);
    for (const auto& cheat : list) {
        flat.push_back(cheat.description);
        flat.push_back(cheat.code);
        flat.push_back(std::string(cheat.custom ? "c" : "") + (cheat.pinned ? "p" : ""));
    }
    return jni::stringsToJava(env, flat);
}

std::mutex indexLock;
std::unique_ptr<cheats::Index> index;

}

#define CHEATS(name) Java_com_swordfish_lemuroid_lib_nativelib_NativeCheats_##name

extern "C" {

JNIEXPORT jobjectArray JNICALL CHEATS(nativeParseCht)(JNIEnv* env, jclass, jstring text) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return cheatsToJava(env, cheats::parseCht(jni::fromJava(env, text)));
    });
}

JNIEXPORT jstring JNICALL CHEATS(nativeWriteCht)(JNIEnv* env, jclass, jobjectArray list) {
    return jni::guarded(env, static_cast<jstring>(nullptr), [&]() -> jstring {
        return jni::toJava(env, cheats::writeCht(cheatsFromJava(env, list)));
    });
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeParseImport)(JNIEnv* env, jclass, jstring text) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return cheatsToJava(env, cheats::parseImport(jni::fromJava(env, text)));
    });
}

// The skipped count first, then the cheats (flat, as cheatsToJava).
JNIEXPORT jobjectArray JNICALL CHEATS(nativeImport)(JNIEnv* env, jclass, jstring text) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        auto result = cheats::importCheats(jni::fromJava(env, text));
        std::vector<std::string> flat { std::to_string(result.skipped) };
        for (const auto& cheat : result.cheats) {
            flat.push_back(cheat.description);
            flat.push_back(cheat.code);
            flat.push_back(std::string(cheat.custom ? "c" : "") + (cheat.pinned ? "p" : ""));
        }
        return jni::stringsToJava(env, flat);
    });
}

JNIEXPORT jboolean JNICALL CHEATS(nativeIsValidCode)(JNIEnv* env, jclass, jstring code) {
    return jni::guarded(env, JNI_FALSE, [&]() -> jboolean {
        return cheats::isValidCode(jni::fromJava(env, code)) ? JNI_TRUE : JNI_FALSE;
    });
}

JNIEXPORT jstring JNICALL CHEATS(nativeCleanDescription)(JNIEnv* env, jclass, jstring description) {
    return jni::guarded(env, static_cast<jstring>(nullptr), [&]() -> jstring {
        return jni::toJava(env, cheats::cleanDescription(jni::fromJava(env, description)));
    });
}

JNIEXPORT jboolean JNICALL CHEATS(nativeLooksLikeCht)(JNIEnv* env, jclass, jstring text) {
    return jni::guarded(env, JNI_FALSE, [&]() -> jboolean {
        return cheats::looksLikeCht(jni::fromJava(env, text)) ? JNI_TRUE : JNI_FALSE;
    });
}

JNIEXPORT jstring JNICALL CHEATS(nativeCodeFromLines)(JNIEnv* env, jclass, jstring text) {
    return jni::toJava(env, cheats::codeFromLines(jni::fromJava(env, text)));
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeCodeLines)(JNIEnv* env, jclass, jstring code) {
    return jni::stringsToJava(env, cheats::codeLines(jni::fromJava(env, code)));
}

JNIEXPORT jstring JNICALL CHEATS(nativeNormalizedCode)(JNIEnv* env, jclass, jstring code) {
    return jni::toJava(env, cheats::normalizedCode(jni::fromJava(env, code)));
}

JNIEXPORT jstring JNICALL CHEATS(nativeChtFileName)(JNIEnv* env, jclass, jstring title) {
    return jni::toJava(env, cheats::chtFileName(jni::fromJava(env, title)));
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeMergeDownloaded)(JNIEnv* env, jclass, jobjectArray files) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        std::vector<std::vector<cheats::Cheat>> lists;
        jsize count = env->GetArrayLength(files);
        for (jsize i = 0; i < count; i++) {
            auto list = static_cast<jobjectArray>(env->GetObjectArrayElement(files, i));
            lists.push_back(cheatsFromJava(env, list));
            env->DeleteLocalRef(list);
        }
        return cheatsToJava(env, cheats::mergeDownloaded(lists));
    });
}

/** The new list; how many were added goes in count[0]. */
JNIEXPORT jobjectArray JNICALL CHEATS(nativeAddImported)(JNIEnv* env, jclass, jobjectArray current, jobjectArray imported, jintArray count) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        int added = 0;
        auto result = cheats::addImported(cheatsFromJava(env, current), cheatsFromJava(env, imported), added);
        jint value = added;
        env->SetIntArrayRegion(count, 0, 1, &value);
        return cheatsToJava(env, result);
    });
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeRestoreDatabase)(JNIEnv* env, jclass, jobjectArray current, jobjectArray downloaded, jintArray count) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        int restored = 0;
        auto result = cheats::restoreDatabase(cheatsFromJava(env, current), cheatsFromJava(env, downloaded), restored);
        jint value = restored;
        env->SetIntArrayRegion(count, 0, 1, &value);
        return cheatsToJava(env, result);
    });
}

JNIEXPORT jboolean JNICALL CHEATS(nativeHasIndex)(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> guard(indexLock);
    return index != nullptr ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL CHEATS(nativeLoadIndex)(JNIEnv* env, jclass, jstring text) {
    jni::guarded(env, 0, [&]() -> int {
        auto loaded = std::make_unique<cheats::Index>(jni::fromJava(env, text));
        std::lock_guard<std::mutex> guard(indexLock);
        index = std::move(loaded);
        return 0;
    });
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeMatchIndex)(JNIEnv* env, jclass, jstring system, jstring gameName) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        std::vector<std::string> result;
        {
            std::lock_guard<std::mutex> guard(indexLock);
            if (index) result = index->match(jni::fromJava(env, system), jni::fromJava(env, gameName));
        }
        return jni::stringsToJava(env, result);
    });
}

/** Options as { key, name, value count, values... } one after the other. */
JNIEXPORT jobjectArray JNICALL CHEATS(nativeFbneoParseOptions)(JNIEnv* env, jclass, jobjectArray keys, jobjectArray descriptions) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        std::vector<cheats::fbneo::Variable> variables;
        auto keyList = jni::stringsFromJava(env, keys);
        auto descriptionList = jni::stringsFromJava(env, descriptions);
        for (size_t i = 0; i < keyList.size() && i < descriptionList.size(); i++) variables.push_back({keyList[i], descriptionList[i]});
        std::vector<std::string> flat;
        for (const auto& option : cheats::fbneo::parseOptions(variables)) {
            flat.push_back(option.key);
            flat.push_back(option.name);
            flat.push_back(std::to_string(option.values.size()));
            flat.insert(flat.end(), option.values.begin(), option.values.end());
        }
        return jni::stringsToJava(env, flat);
    });
}

JNIEXPORT jstring JNICALL CHEATS(nativeFbneoLabel)(JNIEnv* env, jclass, jstring value) {
    return jni::toJava(env, cheats::fbneo::label(jni::fromJava(env, value)));
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeFbneoIncludes)(JNIEnv* env, jclass, jstring text) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return jni::stringsToJava(env, cheats::fbneo::includes(jni::fromJava(env, text)));
    });
}

JNIEXPORT jboolean JNICALL CHEATS(nativeFbneoLooksLikeCheatFile)(JNIEnv* env, jclass, jstring text) {
    return jni::guarded(env, JNI_FALSE, [&]() -> jboolean {
        return cheats::fbneo::looksLikeCheatFile(jni::fromJava(env, text)) ? JNI_TRUE : JNI_FALSE;
    });
}

JNIEXPORT jboolean JNICALL CHEATS(nativeFbneoIsValidName)(JNIEnv* env, jclass, jstring name) {
    return cheats::fbneo::isValidName(jni::fromJava(env, name)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL CHEATS(nativeFbneoRomset)(JNIEnv* env, jclass, jstring fileName) {
    auto romset = cheats::fbneo::romset(jni::fromJava(env, fileName));
    return romset.empty() ? nullptr : jni::toJava(env, romset);
}

JNIEXPORT jstring JNICALL CHEATS(nativeFbneoArchiveEntryName)(JNIEnv* env, jclass, jstring path) {
    auto name = cheats::fbneo::archiveEntryName(jni::fromJava(env, path));
    return name.empty() ? nullptr : jni::toJava(env, name);
}

}

extern "C" {

JNIEXPORT jobjectArray JNICALL CHEATS(nativeRemove)(JNIEnv* env, jclass, jobjectArray current, jobjectArray removed) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return cheatsToJava(env, cheats::removeCheats(cheatsFromJava(env, current), cheatsFromJava(env, removed)));
    });
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeEdit)(JNIEnv* env, jclass, jobjectArray current, jobjectArray oldAndEdited) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        auto pair = cheatsFromJava(env, oldAndEdited);
        auto list = cheatsFromJava(env, current);
        if (pair.size() != 2) return cheatsToJava(env, list);
        return cheatsToJava(env, cheats::editCheat(list, pair[0], pair[1]));
    });
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeSetPinned)(JNIEnv* env, jclass, jobjectArray current, jobjectArray which, jboolean pinned) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return cheatsToJava(env, cheats::setPinned(cheatsFromJava(env, current), cheatsFromJava(env, which), pinned == JNI_TRUE));
    });
}

JNIEXPORT jobjectArray JNICALL CHEATS(nativeCodesForCore)(JNIEnv* env, jclass, jstring coreId, jobjectArray codes) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        return jni::stringsToJava(env, cheats::codesForCore(jni::fromJava(env, coreId), jni::stringsFromJava(env, codes)));
    });
}

JNIEXPORT jboolean JNICALL CHEATS(nativeCoreAppliesCheats)(JNIEnv* env, jclass, jstring coreId) {
    return cheats::coreAppliesCheats(jni::fromJava(env, coreId)) ? JNI_TRUE : JNI_FALSE;
}

}
