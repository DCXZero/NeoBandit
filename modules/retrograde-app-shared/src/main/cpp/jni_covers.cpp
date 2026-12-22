// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for library/covers (Kotlin: lib.nativelib.NativeCovers).

#include <jni.h>

#include "jniutils.h"
#include "library/covers.h"

using namespace lemuroid;

extern "C" {

JNIEXPORT jlong JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCovers_nativeCreate(JNIEnv* env, jclass, jbyteArray list) {
    return jni::guarded(env, jlong(0), [&] {
        std::string text(static_cast<size_t>(env->GetArrayLength(list)), '\0');
        env->GetByteArrayRegion(list, 0, static_cast<jsize>(text.size()), reinterpret_cast<jbyte*>(text.data()));
        return reinterpret_cast<jlong>(new covers::CoverList(std::move(text)));
    });
}

/** { system, folder, name } or null. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCovers_nativeFind(
    JNIEnv* env, jclass, jlong pointer, jstring system, jobjectArray names
) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        auto* list = reinterpret_cast<covers::CoverList*>(pointer);
        const auto cover = list->find(jni::fromJava(env, system), jni::stringsFromJava(env, names));
        return cover ? jni::stringsToJava(env, {cover->system, cover->folder, cover->name}) : nullptr;
    });
}

}
