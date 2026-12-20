// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for coreoptions/ (Kotlin: lib.nativelib.NativeCoreOptions).

#include <jni.h>

#include "jniutils.h"
#include "coreoptions/coreoptions.h"

using namespace lemuroid;

namespace {

jobjectArray variablesToJava(JNIEnv* env, const std::vector<catalog::CoreVariable>& variables) {
    std::vector<std::string> flat;
    flat.reserve(variables.size() * 2);
    for (const auto& variable : variables) {
        flat.push_back(variable.key);
        flat.push_back(variable.value);
    }
    return jni::stringsToJava(env, flat);
}

std::optional<std::vector<std::string>> optionalStrings(JNIEnv* env, jobjectArray array) {
    if (array == nullptr) return std::nullopt;
    return jni::stringsFromJava(env, array);
}

} // namespace

extern "C" {

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativePreferenceKey(
        JNIEnv* env, jclass, jstring key, jstring coreName) {
    return jni::toJava(env, coreoptions::preferenceKey(jni::fromJava(env, key), jni::fromJava(env, coreName)));
}

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeOriginalKey(
        JNIEnv* env, jclass, jstring preferenceKey, jstring coreName) {
    return jni::toJava(env, coreoptions::originalKey(jni::fromJava(env, preferenceKey), jni::fromJava(env, coreName)));
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeMatches(
        JNIEnv* env, jclass, jstring settingKey, jstring coreKey) {
    return coreoptions::matches(jni::fromJava(env, settingKey), jni::fromJava(env, coreKey));
}

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeResolveKey(
        JNIEnv* env, jclass, jstring settingKey, jstring gameFileName) {
    return jni::toJava(env, coreoptions::resolveKey(jni::fromJava(env, settingKey), jni::optionalFromJava(env, gameFileName)));
}

/** stored: { preference key, value, "t" text / "b" switch } triples. Returns { key, value } pairs; null for an unknown config. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeOptionsForCore(
        JNIEnv* env, jclass, jstring systemId, jstring coreId, jobjectArray stored, jstring gameFileName) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        const auto* system = catalog::findSystemById(jni::fromJava(env, systemId));
        if (system == nullptr) return nullptr;
        std::string core = jni::fromJava(env, coreId);
        const catalog::SystemCoreConfig* config = nullptr;
        for (const auto& it : system->cores) {
            if (it.coreId == core) config = &it;
        }
        if (config == nullptr) return nullptr;

        auto flat = jni::stringsFromJava(env, stored);
        std::vector<coreoptions::StoredValue> values;
        for (size_t i = 0; i + 2 < flat.size(); i += 3) {
            values.push_back({.preferenceKey = flat[i], .value = flat[i + 1], .isText = flat[i + 2] == "t"});
        }
        return variablesToJava(env, coreoptions::optionsForCore(*config, values, jni::optionalFromJava(env, gameFileName)));
    });
}

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeLemuroidDefaults(
        JNIEnv* env, jclass, jstring coreId, jstring preferredSystemId) {
    return variablesToJava(env, coreoptions::lemuroidDefaults(jni::fromJava(env, coreId), jni::optionalFromJava(env, preferredSystemId)));
}

/** { name, values... }, or null. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeParseDescription(
        JNIEnv* env, jclass, jstring description) {
    auto parsed = coreoptions::parseDescription(jni::fromJava(env, description));
    if (!parsed) return nullptr;
    std::vector<std::string> flat{parsed->name};
    flat.insert(flat.end(), parsed->values.begin(), parsed->values.end());
    return jni::stringsToJava(env, flat);
}

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeEntryValues(
        JNIEnv* env, jclass, jobjectArray settingValues, jobjectArray offeredValues, jobjectArray appValues, jobjectArray coreValues) {
    return jni::stringsToJava(env, coreoptions::entryValues(
            jni::stringsFromJava(env, settingValues),
            optionalStrings(env, offeredValues),
            jni::stringsFromJava(env, appValues),
            jni::stringsFromJava(env, coreValues)));
}

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeDefaultValue(
        JNIEnv* env, jclass, jobjectArray entryValues, jstring lemuroidDefault, jstring coreDefault, jstring current) {
    return jni::toJava(env, coreoptions::defaultValue(
            jni::stringsFromJava(env, entryValues),
            jni::optionalFromJava(env, lemuroidDefault),
            jni::optionalFromJava(env, coreDefault),
            jni::fromJava(env, current)));
}

JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeCurrentIndex(
        JNIEnv* env, jclass, jobjectArray entryValues, jstring current) {
    return coreoptions::currentIndex(jni::stringsFromJava(env, entryValues), jni::fromJava(env, current));
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeIsSwitch(
        JNIEnv* env, jclass, jobjectArray entryValues) {
    return coreoptions::isSwitch(jni::stringsFromJava(env, entryValues));
}

/** { key, current, core default, value count, values... } per setting. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeSnapshotOptions(
        JNIEnv* env, jclass, jstring coreId, jstring snapshotJson) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        std::vector<std::string> flat;
        for (const auto& option : coreoptions::snapshotOptions(jni::fromJava(env, coreId), jni::fromJava(env, snapshotJson))) {
            flat.push_back(option.key);
            flat.push_back(option.current);
            flat.push_back(option.coreDefault);
            flat.push_back(std::to_string(option.values.size()));
            flat.insert(flat.end(), option.values.begin(), option.values.end());
        }
        return jni::stringsToJava(env, flat);
    });
}

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCoreOptions_nativeDsUsername(
        JNIEnv* env, jclass, jstring value) {
    return jni::toJava(env, coreoptions::dsUsername(jni::fromJava(env, value)));
}

} // extern "C"
