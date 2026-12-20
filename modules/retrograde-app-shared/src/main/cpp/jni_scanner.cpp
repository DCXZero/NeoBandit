// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for scanner/serialscanner (Kotlin: lib.storage.scanner.SerialScanner).

#include <jni.h>

#include "jniutils.h"
#include "scanner/serialscanner.h"

using namespace lemuroid;

extern "C" {

JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_storage_scanner_SerialScanner_nativeBytesNeeded(
    JNIEnv* env, jobject, jstring fileName
) {
    return static_cast<jint>(scanner::bytesNeeded(jni::fromJava(env, fileName)));
}

/** Returns { serial, systemId }, each null when unknown. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_storage_scanner_SerialScanner_nativeExtractInfo(
    JNIEnv* env, jobject, jstring fileName, jbyteArray data, jint size
) {
    jbyte* bytes = env->GetByteArrayElements(data, nullptr);
    auto info = scanner::extractInfo(
        jni::fromJava(env, fileName),
        reinterpret_cast<const uint8_t*>(bytes),
        static_cast<size_t>(size)
    );
    env->ReleaseByteArrayElements(data, bytes, JNI_ABORT);

    jobjectArray result = env->NewObjectArray(2, env->FindClass("java/lang/String"), nullptr);
    env->SetObjectArrayElement(result, 0, jni::toJava(env, info.serial));
    env->SetObjectArrayElement(result, 1, jni::toJava(env, info.systemId));
    return result;
}

}
