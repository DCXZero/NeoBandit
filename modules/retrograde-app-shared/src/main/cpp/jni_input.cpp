// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for input/ (Kotlin: lib.nativelib.NativeInput).

#include <jni.h>

#include <cstdio>

#include "jniutils.h"
#include "input/controllers.h"
#include "input/keypad.h"
#include "input/remaps.h"
#include "input/turbo.h"
#include "util/numbers.h"

using namespace lemuroid;

namespace {

/** Only the names matter to the rules. */
std::vector<catalog::ControllerConfig> controllersFromJava(JNIEnv* env, jobjectArray names) {
    std::vector<catalog::ControllerConfig> result;
    for (auto& name : jni::stringsFromJava(env, names)) {
        result.push_back({.name = std::move(name), .displayName = "", .touchControllerId = ""});
    }
    return result;
}

/** -1: unknown, 0: false, 1: true. */
std::optional<bool> optionalBool(jint value) {
    if (value < 0) return std::nullopt;
    return value != 0;
}

jint fromOptional(std::optional<bool> value) {
    return value ? (*value ? 1 : 0) : -1;
}

std::vector<uint8_t> bytesFromJava(JNIEnv* env, jbyteArray array) {
    std::vector<uint8_t> result;
    if (array == nullptr) return result;
    jsize count = env->GetArrayLength(array);
    result.resize(count);
    if (count > 0) env->GetByteArrayRegion(array, 0, count, reinterpret_cast<jbyte*>(result.data()));
    return result;
}

jbyteArray bytesToJava(JNIEnv* env, const std::string& bytes) {
    jbyteArray result = env->NewByteArray(static_cast<jsize>(bytes.size()));
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    if (!bytes.empty()) env->SetByteArrayRegion(result, 0, static_cast<jsize>(bytes.size()), reinterpret_cast<const jbyte*>(bytes.data()));
    return result;
}

/** A float as text that reads back as the same float. */
std::string exactFloat(float value) {
    return numbers::format(static_cast<double>(value), 9);
}

using KeypadState = std::pair<std::vector<input::KeypadKey>, input::KeypadSticks>;

input::Turbo* turbo(jlong handle) {
    return reinterpret_cast<input::Turbo*>(handle);
}

jintArray pairsToJava(JNIEnv* env, const std::vector<input::Turbo::PortButton>& pairs) {
    std::vector<int> flat;
    for (const auto& [port, button] : pairs) {
        flat.push_back(port);
        flat.push_back(button);
    }
    return jni::intsToJava(env, flat);
}

} // namespace

extern "C" {

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeControllerPreferenceKey(
        JNIEnv* env, jclass, jstring systemDbName, jstring coreName, jint port) {
    return jni::toJava(env, input::controllerPreferenceKey(jni::fromJava(env, systemDbName), jni::fromJava(env, coreName), port));
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeSupportsAutomatic(
        JNIEnv* env, jclass, jint port, jobjectArray names) {
    return input::supportsAutomatic(port, controllersFromJava(env, names));
}

JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeChooseController(
        JNIEnv* env, jclass, jint port, jobjectArray names, jstring chosen, jint sixButtons, jint vertical) {
    return input::chooseController(
            port, controllersFromJava(env, names), jni::optionalFromJava(env, chosen), optionalBool(sixButtons), optionalBool(vertical));
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeUsesAutomatic(
        JNIEnv* env, jclass, jobjectArray names, jstring chosen) {
    return input::usesAutomatic(controllersFromJava(env, names), jni::optionalFromJava(env, chosen));
}

JNIEXPORT jbyteArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeSegaIoSupport(
        JNIEnv* env, jclass, jbyteArray head, jstring fileName) {
    return jni::guarded(env, static_cast<jbyteArray>(nullptr), [&]() -> jbyteArray {
        auto io = input::segaIoSupport(bytesFromJava(env, head), jni::fromJava(env, fileName));
        return io ? bytesToJava(env, *io) : nullptr;
    });
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeSegaSixButtons(
        JNIEnv* env, jclass, jstring title, jbyteArray ioSupport) {
    std::optional<std::string> io;
    if (ioSupport != nullptr) {
        auto bytes = bytesFromJava(env, ioSupport);
        io = std::string(bytes.begin(), bytes.end());
    }
    return input::segaSixButtons(jni::fromJava(env, title), io);
}

JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeArcadeSixButtons(
        JNIEnv* env, jclass, jintArray joypadButtons) {
    return fromOptional(input::arcadeSixButtons(jni::intsFromJava(env, joypadButtons)));
}

JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeWonderSwanVertical(
        JNIEnv* env, jclass, jbyteArray footer) {
    return fromOptional(input::wonderSwanVertical(bytesFromJava(env, footer)));
}

/** { port, button, target } triples. */
JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeParseRemaps(
        JNIEnv* env, jclass, jstring text) {
    return jni::guarded(env, static_cast<jintArray>(nullptr), [&]() -> jintArray {
        std::vector<int> flat;
        for (const auto& [port, buttons] : input::parseRemaps(jni::fromJava(env, text))) {
            for (const auto& [source, target] : buttons) {
                flat.push_back(port);
                flat.push_back(source);
                flat.push_back(target);
            }
        }
        return jni::intsToJava(env, flat);
    });
}

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeRemapFolders(
        JNIEnv* env, jclass, jstring coreId) {
    return jni::stringsToJava(env, input::remapFolders(jni::fromJava(env, coreId)));
}

JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboTimings(JNIEnv* env, jclass) {
    return jni::intsToJava(env, {input::TURBO_PRESS_MS, input::TURBO_RELEASE_MS});
}

JNIEXPORT jlong JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboCreate(JNIEnv*, jclass) {
    return reinterpret_cast<jlong>(new input::Turbo());
}

JNIEXPORT void JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboDestroy(JNIEnv*, jclass, jlong handle) {
    delete turbo(handle);
}

JNIEXPORT void JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboSetHeld(
        JNIEnv*, jclass, jlong handle, jint port, jboolean held) {
    turbo(handle)->setTurboHeld(port, held);
}

/** Turbo::Action's position: 0 pass, 1 consumed, 2 start repeat, 3 stop repeat. */
JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboOnButton(
        JNIEnv*, jclass, jlong handle, jint port, jint button, jboolean pressed) {
    return static_cast<jint>(turbo(handle)->onButton(port, button, pressed));
}

JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboReleaseAll(
        JNIEnv* env, jclass, jlong handle) {
    return pairsToJava(env, turbo(handle)->releaseAll());
}

JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboClear(
        JNIEnv* env, jclass, jlong handle, jboolean forget) {
    return pairsToJava(env, turbo(handle)->clear(forget));
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboBeginRestore(
        JNIEnv*, jclass, jlong handle) {
    return turbo(handle)->beginRestore();
}

JNIEXPORT void JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboRestore(
        JNIEnv* env, jclass, jlong handle, jstring saved) {
    turbo(handle)->restore(input::Turbo::decode(jni::fromJava(env, saved)));
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboTakeChanged(
        JNIEnv*, jclass, jlong handle) {
    return turbo(handle)->takeChanged();
}

JNIEXPORT jintArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboButtons(
        JNIEnv* env, jclass, jlong handle, jint port) {
    auto buttons = turbo(handle)->buttons(port);
    return jni::intsToJava(env, std::vector<int>(buttons.begin(), buttons.end()));
}

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeTurboEncode(
        JNIEnv* env, jclass, jlong handle) {
    return jni::toJava(env, turbo(handle)->encode());
}

} // extern "C"

extern "C" {

/** { label, kind (0 button, 1 stick, 2 keyboard), code, x, y } per key. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeKeypadFor(
        JNIEnv* env, jclass, jstring coreId) {
    std::vector<std::string> flat;
    for (const auto& key : input::keypadFor(jni::fromJava(env, coreId))) {
        flat.push_back(key.label);
        flat.push_back(std::to_string(static_cast<int>(key.kind)));
        flat.push_back(std::to_string(key.code));
        flat.push_back(exactFloat(key.x));
        flat.push_back(exactFloat(key.y));
    }
    return jni::stringsToJava(env, flat);
}

JNIEXPORT jlong JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeKeypadSticksCreate(
        JNIEnv* env, jclass, jstring coreId) {
    return reinterpret_cast<jlong>(new KeypadState(
            input::keypadFor(jni::fromJava(env, coreId)), input::KeypadSticks()));
}

JNIEXPORT void JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeKeypadSticksDestroy(
        JNIEnv*, jclass, jlong handle) {
    delete reinterpret_cast<KeypadState*>(handle);
}

/** Where the key's stick points now: { x, y }. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeInput_nativeKeypadSticksOnKey(
        JNIEnv* env, jclass, jlong handle, jint index, jboolean pressed) {
    auto* state = reinterpret_cast<KeypadState*>(handle);
    auto [x, y] = state->second.onKey(state->first, index, pressed);
    jfloat values[2] = {x, y};
    jfloatArray result = env->NewFloatArray(2);
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    env->SetFloatArrayRegion(result, 0, 2, values);
    return result;
}

} // extern "C"
