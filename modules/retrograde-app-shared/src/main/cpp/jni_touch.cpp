// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for touch/ (Kotlin: com.swordfish.touchinput.nativelib.NativeTouch, in the
// touch controls module, which loads this same library).

#include <jni.h>

#include "jniutils.h"
#include "touch/tilt.h"
#include "touch/touchsettings.h"

using namespace lemuroid;

namespace {

touch::TiltFilter* filter(jlong handle) {
    return reinterpret_cast<touch::TiltFilter*>(handle);
}

jfloatArray floatsToJava(JNIEnv* env, std::initializer_list<float> values) {
    std::vector<jfloat> data(values.begin(), values.end());
    jfloatArray result = env->NewFloatArray(static_cast<jsize>(data.size()));
    env->SetFloatArrayRegion(result, 0, static_cast<jsize>(data.size()), data.data());
    return result;
}

} // namespace

extern "C" {

JNIEXPORT jstring JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativePreferenceKey(
        JNIEnv* env, jclass, jstring controllerId, jint orientation) {
    return jni::toJava(env, touch::preferenceKey(jni::fromJava(env, controllerId), static_cast<touch::Orientation>(orientation)));
}

/** { scale, rotation, marginX, marginY }. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeDefaultSettings(
        JNIEnv* env, jclass, jfloat leftInsetDp, jfloat rightInsetDp, jfloat bottomInsetDp) {
    auto settings = touch::defaultSettings(leftInsetDp, rightInsetDp, bottomInsetDp);
    return floatsToJava(env, {settings.scale, settings.rotation, settings.marginX, settings.marginY});
}

JNIEXPORT jstring JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeEncode(
        JNIEnv* env, jclass, jfloat scale, jfloat rotation, jfloat marginX, jfloat marginY) {
    return jni::toJava(env, touch::encode({.scale = scale, .rotation = rotation, .marginX = marginX, .marginY = marginY}));
}

/** { scale, rotation, marginX, marginY }, or null if damaged. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeDecode(
        JNIEnv* env, jclass, jstring json) {
    return jni::guarded(env, static_cast<jfloatArray>(nullptr), [&]() -> jfloatArray {
        auto settings = touch::decode(jni::fromJava(env, json));
        if (!settings) return nullptr;
        return floatsToJava(env, {settings->scale, settings->rotation, settings->marginX, settings->marginY});
    });
}

JNIEXPORT jlong JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeTiltCreate(JNIEnv*, jclass) {
    return reinterpret_cast<jlong>(new touch::TiltFilter());
}

JNIEXPORT void JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeTiltDestroy(JNIEnv*, jclass, jlong handle) {
    delete filter(handle);
}

JNIEXPORT void JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeTiltSetSensitivity(
        JNIEnv*, jclass, jlong handle, jfloat sensitivity) {
    filter(handle)->setSensitivity(sensitivity);
}

JNIEXPORT void JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeTiltReset(JNIEnv*, jclass, jlong handle) {
    filter(handle)->reset();
}

/** { x, y }, or null while the resting position is measured. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeTiltOnOrientation(
        JNIEnv* env, jclass, jlong handle, jfloat pitch, jfloat roll) {
    auto tilt = filter(handle)->onOrientation(pitch, roll);
    if (!tilt) return nullptr;
    return floatsToJava(env, {tilt->first, tilt->second});
}

/** The tilt as { cross x, cross y } (int values), stick { x, y } and buttons { left, right } (0/1). */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeTiltControls(
        JNIEnv* env, jclass, jfloat x, jfloat y) {
    auto [crossX, crossY] = touch::tiltCross(x, y);
    auto [stickX, stickY] = touch::tiltAnalog(x, y);
    auto [left, right] = touch::tiltButtons(x, y);
    return floatsToJava(env, {
            static_cast<float>(crossX), static_cast<float>(crossY), stickX, stickY,
            left ? 1.0f : 0.0f, right ? 1.0f : 0.0f});
}

} // extern "C"
