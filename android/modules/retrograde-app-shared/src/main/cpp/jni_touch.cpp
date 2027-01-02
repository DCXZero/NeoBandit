// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: JNI bridge for touch/ (Kotlin: com.swordfish.touchinput.nativelib.NativeTouch, in the
// touch controls module, which loads this same library).

#include <jni.h>

#include <algorithm>
#include <array>

#include "jniutils.h"
#include "touch/engine.h"
#include "touch/layout.h"
#include "touch/skin.h"
#include "touch/tilt.h"
#include "touch/touchsettings.h"

using namespace lemuroid;

namespace {

touch::TiltFilter* filter(jlong handle) {
    return reinterpret_cast<touch::TiltFilter*>(handle);
}

/** The on-screen controls of one game screen (Kotlin: NativeTouch.Controls), used from the UI thread. */
struct Controls {
    touch::Engine engine;
    float density = 1, opacity = 1;
    std::vector<touch::Shape> shapes;
    /** The shapes as Kotlin gets them. */
    std::vector<jfloat> shapeFloats;
    std::vector<jint> shapeInts;
};

Controls* controls(jlong handle) {
    return reinterpret_cast<Controls*>(handle);
}

/** Tells Kotlin what a call changed; see NativeTouch.Controls for the arrays. */
void report(JNIEnv* env, const Controls& controls, const touch::Engine::Changes& changes, jintArray ints, jfloatArray floats) {
    touch::Point screen;
    const bool screenTouched = controls.engine.screenTouch(screen);
    const auto& pad = controls.engine.pad();
    const jint flags = (changes.pad ? 1 : 0) | (changes.look ? 2 : 0) | (changes.pressFeedback ? 4 : 0) |
                       (changes.releaseFeedback ? 8 : 0) | (screenTouched ? 16 : 0);
    const std::array<jint, 4> intValues = {static_cast<jint>(changes.appPressed), static_cast<jint>(changes.appReleased),
                                           flags, static_cast<jint>(pad.buttons)};
    const std::array<jfloat, 6> floatValues = {pad.leftX, pad.leftY, pad.rightX, pad.rightY, screen.x, screen.y};
    env->SetIntArrayRegion(ints, 0, intValues.size(), intValues.data());
    env->SetFloatArrayRegion(floats, 0, floatValues.size(), floatValues.data());
}

jfloatArray floatsToJava(JNIEnv* env, std::initializer_list<float> values) {
    std::vector<jfloat> data(values.begin(), values.end());
    jfloatArray result = env->NewFloatArray(static_cast<jsize>(data.size()));
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    env->SetFloatArrayRegion(result, 0, static_cast<jsize>(data.size()), data.data());
    return result;
}

} // namespace

extern "C" {

JNIEXPORT jstring JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativePreferenceKey(
        JNIEnv* env, jclass, jstring controllerId, jint orientation) {
    return jni::toJava(env, touch::preferenceKey(jni::fromJava(env, controllerId), static_cast<touch::Orientation>(orientation)));
}

JNIEXPORT jstring JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeSignOf(
        JNIEnv* env, jclass, jstring controllerId, jint button) {
    return jni::toJava(env, touch::signOf(jni::fromJava(env, controllerId), button));
}

/** { scale, rotation, marginX, marginY, opacity }. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeDefaultSettings(
        JNIEnv* env, jclass, jfloat leftInsetDp, jfloat rightInsetDp, jfloat bottomInsetDp) {
    auto settings = touch::defaultSettings(leftInsetDp, rightInsetDp, bottomInsetDp);
    return floatsToJava(env, {settings.scale, settings.rotation, settings.marginX, settings.marginY, settings.opacity});
}

JNIEXPORT jstring JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeEncode(
        JNIEnv* env, jclass, jfloat scale, jfloat rotation, jfloat marginX, jfloat marginY, jfloat opacity) {
    return jni::toJava(env, touch::encode({.scale = scale, .rotation = rotation, .marginX = marginX,
                                           .marginY = marginY, .opacity = opacity}));
}

/** { scale, rotation, marginX, marginY, opacity }, or null if damaged. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeDecode(
        JNIEnv* env, jclass, jstring json) {
    return jni::guarded(env, static_cast<jfloatArray>(nullptr), [&]() -> jfloatArray {
        auto settings = touch::decode(jni::fromJava(env, json));
        if (!settings) return nullptr;
        return floatsToJava(env, {settings->scale, settings->rotation, settings->marginX, settings->marginY, settings->opacity});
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

JNIEXPORT jlong JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsCreate(JNIEnv* env, jclass) {
    return jni::guarded(env, jlong{0}, [] { return reinterpret_cast<jlong>(new Controls()); });
}

JNIEXPORT void JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsDestroy(JNIEnv*, jclass, jlong handle) {
    delete controls(handle);
}

/**
 * Works the layout out. [values]: width, height, density, top inset, side max fraction, aspect ratio,
 * scale, rotation, marginX, marginY, opacity. [flags]: 1 landscape, 2 visible, 4 over the game,
 * 8 fast-forward button, 16 turbo button, 32 keypad button. Returns the game picture's place
 * { left, top, right, bottom }.
 */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsLayout(
        JNIEnv* env, jclass, jlong handle, jstring controller, jfloatArray values, jint flags, jintArray remaps,
        jobjectArray keypad, jintArray ints, jfloatArray floats) {
    return jni::guarded(env, static_cast<jfloatArray>(nullptr), [&]() -> jfloatArray {
        std::array<jfloat, 11> v{};
        env->GetFloatArrayRegion(values, 0, v.size(), v.data());
        std::array<jint, 16> targets{};
        env->GetIntArrayRegion(remaps, 0, targets.size(), targets.data());
        touch::Screen screen;
        screen.width = v[0];
        screen.height = v[1];
        screen.density = v[2];
        screen.topInset = v[3];
        screen.sideMaxFraction = v[4];
        screen.aspectRatio = v[5];
        screen.settings = {.scale = v[6], .rotation = v[7], .marginX = v[8], .marginY = v[9], .opacity = v[10]};
        screen.landscape = (flags & 1) != 0;
        screen.controlsVisible = (flags & 2) != 0;
        screen.overGame = (flags & 4) != 0;
        screen.fastForwardButton = (flags & 8) != 0;
        screen.turboButton = (flags & 16) != 0;
        screen.keypadButton = (flags & 32) != 0;
        for (size_t i = 0; i < targets.size(); i++) screen.remaps[i] = static_cast<int8_t>(targets[i]);
        const jsize keys = keypad == nullptr ? 0 : env->GetArrayLength(keypad);
        for (jsize i = 0; i < keys; i++) {
            auto label = static_cast<jstring>(env->GetObjectArrayElement(keypad, i));
            screen.keypad.push_back(jni::fromJava(env, label));
            env->DeleteLocalRef(label);
        }

        auto& c = *controls(handle);
        c.density = screen.density;
        c.opacity = std::clamp(screen.settings.opacity, touch::MIN_OPACITY, 1.0f);
        auto changes = c.engine.setRemaps(screen.remaps);
        const auto more = c.engine.setLayout(touch::layOut(jni::fromJava(env, controller), screen), screen.density);
        changes.appPressed |= more.appPressed;
        changes.appReleased |= more.appReleased;
        changes.pad |= more.pad;
        changes.look = true;
        // A layout that changes under a finger isn't something it did.
        changes.pressFeedback = changes.releaseFeedback = false;
        report(env, c, changes, ints, floats);
        const auto& viewport = c.engine.layout().viewport;
        return floatsToJava(env, {viewport.left, viewport.top, viewport.right, viewport.bottom});
    });
}

/** The labels of the last layout, as drawn shapes count them. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsLabels(
        JNIEnv* env, jclass, jlong handle) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&] {
        return jni::stringsToJava(env, touch::labels(controls(handle)->engine.layout()));
    });
}

/** [action]: 0 down, 1 move, 2 up, 3 every finger gone. */
JNIEXPORT void JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsTouch(
        JNIEnv* env, jclass, jlong handle, jint action, jint finger, jfloat x, jfloat y, jlong timeMillis,
        jintArray ints, jfloatArray floats) {
    auto& c = *controls(handle);
    touch::Engine::Changes changes;
    switch (action) {
        case 0: changes = c.engine.down(finger, x, y, timeMillis); break;
        case 1: changes = c.engine.move(finger, x, y); break;
        case 2: changes = c.engine.up(finger); break;
        default: changes = c.engine.cancel();
    }
    report(env, c, changes, ints, floats);
}

/** [stick]: 1 left, 2 right, 0 none; [x], [y]: -1..1, y up. */
JNIEXPORT void JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsTilt(
        JNIEnv* env, jclass, jlong handle, jint buttons, jboolean dpad, jint stick, jfloat x, jfloat y,
        jintArray ints, jfloatArray floats) {
    auto& c = *controls(handle);
    const auto changes = c.engine.setTilt(
            {.buttons = static_cast<uint32_t>(buttons), .dpad = dpad == JNI_TRUE, .stick = stick, .x = x, .y = y});
    report(env, c, changes, ints, floats);
}

/** The game's buttons (a bit each) the app handles itself from now on. */
JNIEXPORT void JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsAppButtons(
        JNIEnv*, jclass, jlong handle, jint buttons) {
    controls(handle)->engine.setAppButtons(static_cast<uint32_t>(buttons));
}

/**
 * What to draw, back to front: 6 floats a shape (left, top, right, bottom, radius, blur) and 3 ints
 * (kind, color, asset). Returns the number of shapes; when the arrays are too small nothing is
 * written.
 */
JNIEXPORT jint JNICALL Java_com_swordfish_touchinput_nativelib_NativeTouch_nativeControlsDraw(
        JNIEnv* env, jclass, jlong handle, jint turbo, jint active, jfloatArray floats, jintArray ints) {
    return jni::guarded(env, jint{0}, [&]() -> jint {
        auto& c = *controls(handle);
        touch::draw(c.engine, touch::lemuroidClassic(), c.density, c.opacity,
                    {.turbo = static_cast<uint32_t>(turbo), .active = static_cast<uint32_t>(active)}, c.shapes);
        const auto count = static_cast<jsize>(c.shapes.size());
        if (env->GetArrayLength(floats) < count * 6 || env->GetArrayLength(ints) < count * 3) return count;
        c.shapeFloats.clear();
        c.shapeInts.clear();
        for (const auto& shape : c.shapes) {
            c.shapeFloats.insert(c.shapeFloats.end(), {shape.rect.left, shape.rect.top, shape.rect.right,
                                                       shape.rect.bottom, shape.radius, shape.blur});
            c.shapeInts.insert(c.shapeInts.end(), {static_cast<jint>(shape.kind), static_cast<jint>(shape.color),
                                                   shape.asset});
        }
        env->SetFloatArrayRegion(floats, 0, count * 6, c.shapeFloats.data());
        env->SetIntArrayRegion(ints, 0, count * 3, c.shapeInts.data());
        return count;
    });
}

} // extern "C"
