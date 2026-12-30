// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: JNI bridge for bios/bios (Kotlin: lib.bios.BiosManager).

#include <jni.h>

#include "jniutils.h"
#include "bios/bios.h"
#include "util/json.h"

using namespace lemuroid;

extern "C" {

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativeBiosJson(JNIEnv* env, jclass) {
    json::Writer w;
    w.beginArray();
    for (const auto& bios : bios::supportedBios()) {
        w.beginObject();
        w.key("libretroFileName").string(bios.libretroFileName);
        w.key("md5").string(bios.md5);
        w.key("description").string(bios.description);
        w.key("systemId").string(bios.systemId);
        w.key("externalCRC32").string(bios.externalCRC32);
        w.key("externalName").string(bios.externalName);
        w.key("aliases").strings(bios.aliases);
        w.key("sizes");
        if (bios.sizes) {
            w.beginArray();
            for (auto size : *bios.sizes) w.number(static_cast<long long>(size));
            w.endArray();
        } else {
            w.null();
        }
        using bios::Need;
        w.key("need").string(std::string(bios.need == Need::Required ? "Required" : bios.need == Need::Recommended ? "Recommended" : "Optional"));
        w.endObject();
    }
    w.endArray();
    return jni::toJava(env, w.str());
}

/** { index, 1 if by checksum } or null. */
JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativeFind(
    JNIEnv* env, jclass, jstring name, jlong size, jstring crc
) {
    std::optional<std::string> checksum;
    if (crc != nullptr) checksum = jni::fromJava(env, crc);
    auto match = bios::find(jni::fromJava(env, name), size, checksum);
    if (!match) return nullptr;
    return jni::intsToJava(env, {static_cast<int>(match->index), match->byCrc ? 1 : 0});
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativeIsKnownBiosName(
    JNIEnv* env, jclass, jstring name, jlong size
) {
    return bios::isKnownBiosName(jni::fromJava(env, name), size) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativeMissingBiosFiles(
    JNIEnv* env, jclass, jstring systemDbName, jstring coreId, jstring gameTitle, jstring systemDirectory
) {
    std::vector<std::string> missing;
    const auto* system = catalog::findSystemByDbName(jni::fromJava(env, systemDbName));
    std::string core = jni::fromJava(env, coreId);
    if (system != nullptr) {
        for (const auto& config : system->cores) {
            if (config.coreId != core) continue;
            missing = bios::missingBiosFiles(config, jni::fromJava(env, gameTitle), jni::fromJava(env, systemDirectory));
            break;
        }
    }
    return jni::stringsToJava(env, missing);
}

/** { index, 1 if found } of each, one after the other. */
JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativeListed(
    JNIEnv* env, jclass, jstring systemDirectory
) {
    std::vector<int> values;
    for (const auto& one : bios::listed(jni::fromJava(env, systemDirectory))) {
        values.push_back(static_cast<int>(one.index));
        values.push_back(one.found ? 1 : 0);
    }
    return jni::intsToJava(env, values);
}

/** Of games as { system, core, title, missing arcade BIOS } one after the other: { system, file, "1" if required, games }, the same way. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativeNeededFiles(
    JNIEnv* env, jclass, jobjectArray games, jstring systemDirectory
) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        const auto values = jni::stringsFromJava(env, games);
        std::vector<bios::CheckedGame> checked;
        for (size_t i = 0; i + 3 < values.size(); i += 4) checked.push_back({values[i], values[i + 1], values[i + 2], values[i + 3]});
        std::vector<std::string> result;
        for (const auto& needed : bios::neededFiles(checked, jni::fromJava(env, systemDirectory))) {
            result.insert(result.end(), {needed.system, needed.file, needed.need == bios::Need::Required ? "1" : "0", std::to_string(needed.games)});
        }
        return jni::stringsToJava(env, result);
    });
}

JNIEXPORT void JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativeDeleteBiosBefore(
    JNIEnv* env, jclass, jstring systemDirectory, jlong timestampMs
) {
    bios::deleteBiosBefore(jni::fromJava(env, systemDirectory), timestampMs);
}

/** The path to copy the BIOS to, or null when the present copy is kept. */
JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_bios_BiosManager_nativePlanImport(
    JNIEnv* env, jclass, jstring systemDirectory, jint index, jboolean byCrc, jlong timestampMs
) {
    bios::Match match { static_cast<size_t>(index), byCrc == JNI_TRUE };
    return jni::toJava(env, bios::planImport(jni::fromJava(env, systemDirectory), match, timestampMs));
}

}
