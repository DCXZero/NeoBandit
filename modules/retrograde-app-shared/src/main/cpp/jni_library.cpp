// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for library/metadata and library/filegroups (Kotlin: lib.nativelib.NativeLibraryScan).

#include <jni.h>

#include <charconv>

#include "jniutils.h"
#include "library/filegroups.h"
#include "library/metadata.h"

using namespace lemuroid;

namespace {

std::optional<std::string> optionalString(JNIEnv* env, jstring text) {
    if (text == nullptr) return std::nullopt;
    return jni::fromJava(env, text);
}

std::optional<std::string> element(JNIEnv* env, jobjectArray array, int index) {
    auto text = static_cast<jstring>(env->GetObjectArrayElement(array, index));
    auto result = optionalString(env, text);
    if (text != nullptr) env->DeleteLocalRef(text);
    return result;
}

/** A database row from { name, system, romName, developer, title, score } (null: no row). */
std::optional<metadata::Rom> romFromJava(JNIEnv* env, jobjectArray row) {
    if (row == nullptr) return std::nullopt;
    metadata::Rom rom{
        .name = element(env, row, 0),
        .system = element(env, row, 1),
        .romName = element(env, row, 2),
        .developer = element(env, row, 3),
        .title = element(env, row, 4),
        .score = std::nullopt,
    };
    if (auto score = element(env, row, 5)) {
        int value = 0;
        auto [end, error] = std::from_chars(score->data(), score->data() + score->size(), value);
        if (error == std::errc()) rom.score = value;
    }
    return rom;
}

jobjectArray strings(JNIEnv* env, const std::vector<std::optional<std::string>>& values) {
    jclass stringClass = env->FindClass("java/lang/String");
    jobjectArray result = env->NewObjectArray(static_cast<jsize>(values.size()), stringClass, nullptr);
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    for (size_t i = 0; i < values.size(); i++) {
        if (!values[i]) continue;
        jstring text = jni::toJava(env, *values[i]);
        env->SetObjectArrayElement(result, static_cast<jsize>(i), text);
        env->DeleteLocalRef(text);
    }
    env->DeleteLocalRef(stringClass);
    return result;
}

metadata::File fileFromJava(JNIEnv* env, jstring name, jlong size, jstring crc, jstring serial, jstring path, jstring systemDbName) {
    return metadata::File{
        .name = jni::fromJava(env, name),
        .size = size,
        .crc = optionalString(env, crc),
        .serial = optionalString(env, serial),
        .path = optionalString(env, path),
        .systemDbName = optionalString(env, systemDbName),
    };
}

}

extern "C" {

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLibraryScan_nativeArcadeSystems(JNIEnv* env, jclass) {
    const auto& systems = metadata::arcadeSystems();
    return strings(env, std::vector<std::optional<std::string>>(systems.begin(), systems.end()));
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLibraryScan_nativeNeedsArcadeLookup(
    JNIEnv* env, jclass, jstring name, jstring path
) {
    metadata::File file;
    file.name = jni::fromJava(env, name);
    file.path = optionalString(env, path);
    return metadata::needsArcadeLookup(file) && !metadata::isArcadeBios(file) ? JNI_TRUE : JNI_FALSE;
}

/** { name, system, romName, developer, thumbnail, score } or null. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLibraryScan_nativeIdentify(
    JNIEnv* env, jclass,
    jstring name, jlong size, jstring crc, jstring serial, jstring path, jstring systemDbName,
    jobjectArray byCrc, jobjectArray bySerial, jobjectArray byFileName, jobjectArray arcade
) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        auto file = fileFromJava(env, name, size, crc, serial, path, systemDbName);
        metadata::Candidates candidates{
            .byCrc = romFromJava(env, byCrc),
            .bySerial = romFromJava(env, bySerial),
            .byFileName = romFromJava(env, byFileName),
            .arcade = {},
        };
        jsize arcadeCount = arcade != nullptr ? env->GetArrayLength(arcade) : 0;
        for (jsize i = 0; i < arcadeCount; i++) {
            auto row = static_cast<jobjectArray>(env->GetObjectArrayElement(arcade, i));
            if (auto rom = romFromJava(env, row)) candidates.arcade.push_back(*rom);
            if (row != nullptr) env->DeleteLocalRef(row);
        }

        auto metadata = metadata::identify(file, candidates);
        if (!metadata) return nullptr;
        std::optional<std::string> score;
        if (metadata->score) score = std::to_string(*metadata->score);
        return strings(env, {metadata->name, metadata->system, metadata->romName, metadata->developer, metadata->thumbnail, score});
    });
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLibraryScan_nativeIsListFile(
    JNIEnv* env, jclass, jstring name
) {
    return filegroups::isListFile(jni::fromJava(env, name)) ? JNI_TRUE : JNI_FALSE;
}

/** The groups as { primary, data count, data... } one after the other. */
JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLibraryScan_nativeMergeFiles(
    JNIEnv* env, jclass, jobjectArray names, jobjectArray contents
) {
    return jni::guarded(env, static_cast<jintArray>(nullptr), [&]() -> jintArray {
        std::vector<filegroups::File> files;
        jsize count = env->GetArrayLength(names);
        for (jsize i = 0; i < count; i++) {
            files.push_back(filegroups::File{.name = element(env, names, i).value_or(""), .contents = element(env, contents, i)});
        }
        std::vector<jint> encoded;
        for (const auto& group : filegroups::merge(files)) {
            encoded.push_back(static_cast<jint>(group.primary));
            encoded.push_back(static_cast<jint>(group.data.size()));
            for (size_t index : group.data) encoded.push_back(static_cast<jint>(index));
        }
        jintArray result = env->NewIntArray(static_cast<jsize>(encoded.size()));
        if (result == nullptr) return nullptr; // OutOfMemoryError pending
        env->SetIntArrayRegion(result, 0, static_cast<jsize>(encoded.size()), encoded.data());
        return result;
    });
}

}
