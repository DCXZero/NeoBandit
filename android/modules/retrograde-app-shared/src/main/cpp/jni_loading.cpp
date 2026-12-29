// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: JNI of NativeLoading.kt (native/shared/src/loading).
#include <vector>

#include "jniutils.h"
#include "loading/loading.h"

using namespace lemuroid;

extern "C" {

/** In [out]: the bar's left and right, the head's x and y, the eyes' x and y, the head's turn, how open the eyes are. */
JNIEXPORT void JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLoading_nativeAt(JNIEnv* env, jclass, jdouble seconds, jfloatArray out) {
    const auto now = loading::at(seconds);
    const jfloat values[] = {now.left, now.right, now.headX, now.headY, now.eyesX, now.eyesY, now.turn, now.eyesOpen};
    env->SetFloatArrayRegion(out, 0, 8, values);
}

/** The sizes, in NativeLoading.Shape's order; then how far each glow is and how solid. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLoading_nativeShape(JNIEnv* env, jclass, jboolean onLight) {
    return jni::guarded(env, static_cast<jfloatArray>(nullptr), [&]() -> jfloatArray {
        std::vector<jfloat> values {loading::HEAD_HIGH, loading::GAP, loading::BAR_HIGH, loading::LEFT_EYE, loading::RIGHT_EYE, loading::EYE_TOP,
                                    loading::EYE_WIDE, loading::EYE_HIGH, loading::TURN_X, loading::TURN_Y, loading::GLOW_FAR};
        for (int i = 0; i < loading::GLOWS; i++) {
            const auto glow = loading::glow(i, onLight);
            values.insert(values.end(), {glow.away, glow.opacity});
        }
        const auto result = env->NewFloatArray(static_cast<jsize>(values.size()));
        if (result != nullptr) env->SetFloatArrayRegion(result, 0, static_cast<jsize>(values.size()), values.data());
        return result;
    });
}

/** The light's color at the bar's left ([last]: at its right), as 0xRRGGBB. */
JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeLoading_nativeColor(JNIEnv*, jclass, jboolean last, jboolean onLight) {
    return static_cast<jint>(last ? loading::PURPLE : onLight ? loading::CYAN_ON_LIGHT : loading::CYAN);
}

}
