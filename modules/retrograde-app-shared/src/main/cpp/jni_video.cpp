// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for video/ and stats/ (Kotlin: lib.nativelib.NativeVideo, NativeStats).

#include <jni.h>

#include <cmath>
#include <limits>

#include "jniutils.h"
#include "stats/sensors.h"
#include "video/shaders.h"

using namespace lemuroid;

namespace {

stats::LinuxSensors* sensors(jlong handle) { return reinterpret_cast<stats::LinuxSensors*>(handle); }

} // namespace

extern "C" {

/** { shader (Shader's order), blendMinContrastEdge, blendMaxContrastEdge, blendMaxSharpness, hardEdgesSearchMaxError }. */
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeVideo_nativeChooseShader(
    JNIEnv* env, jclass, jstring systemId, jboolean hdMode, jint quality, jstring screenFilter, jboolean glsl3
) {
    return jni::guarded(env, static_cast<jfloatArray>(nullptr), [&]() -> jfloatArray {
        auto hdQuality = quality <= 0 ? video::HdQuality::Low : quality == 1 ? video::HdQuality::Medium : video::HdQuality::High;
        auto choice = video::chooseShader(jni::fromJava(env, systemId), hdMode == JNI_TRUE, hdQuality,
                                          jni::fromJava(env, screenFilter), glsl3 == JNI_TRUE);
        jfloat values[] = {
            static_cast<jfloat>(static_cast<int>(choice.shader)),
            choice.blendMinContrastEdge,
            choice.blendMaxContrastEdge,
            choice.blendMaxSharpness,
            choice.hardEdgesSearchMaxError,
        };
        jfloatArray result = env->NewFloatArray(5);
        if (result != nullptr) env->SetFloatArrayRegion(result, 0, 5, values);
        return result;
    });
}

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeVideo_nativeConsoleSizes(
    JNIEnv* env, jclass, jstring systemId
) {
    return jni::guarded(env, static_cast<jstring>(nullptr), [&]() -> jstring {
        return jni::toJava(env, video::consoleSizes(jni::fromJava(env, systemId)));
    });
}

JNIEXPORT jlong JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeStats_nativeCreate(JNIEnv* env, jclass) {
    return jni::guarded(env, static_cast<jlong>(0), [&]() -> jlong {
        return reinterpret_cast<jlong>(new stats::LinuxSensors());
    });
}

JNIEXPORT void JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeStats_nativeDestroy(JNIEnv*, jclass, jlong handle) {
    delete sensors(handle);
}

/** { cpuTemp, gpuUsage, gpuUsageEstimated (0/1), gpuTemp, residentPages }; NaN: can't be read. */
JNIEXPORT jdoubleArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeStats_nativeSample(JNIEnv* env, jclass, jlong handle) {
    return jni::guarded(env, static_cast<jdoubleArray>(nullptr), [&]() -> jdoubleArray {
        auto* device = sensors(handle);
        const double none = std::numeric_limits<double>::quiet_NaN();
        auto value = [&](auto optional) { return optional ? static_cast<double>(*optional) : none; };
        double cpuTemp = value(device->cpuTemperature());
        double gpuUsage = value(device->gpuUsage()); // before gpuUsageEstimated: it may find the source
        double estimated = device->gpuUsageEstimated() ? 1.0 : 0.0;
        double gpuTemp = value(device->gpuTemperature());
        double resident = value(device->residentPages());
        jdouble values[] = {cpuTemp, gpuUsage, estimated, gpuTemp, resident};
        jdoubleArray result = env->NewDoubleArray(5);
        if (result != nullptr) env->SetDoubleArrayRegion(result, 0, 5, values);
        return result;
    });
}

}
