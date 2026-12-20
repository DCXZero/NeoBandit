// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: JNI bridge for catalog/catalog (Kotlin: lib.nativelib.NativeCatalog).

#include <jni.h>

#include "jniutils.h"
#include "catalog/catalog.h"

using namespace lemuroid;

extern "C" {

JNIEXPORT jstring JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeCatalog_nativeCatalogJson(
    JNIEnv* env, jobject
) {
    return jni::guarded(env, static_cast<jstring>(nullptr), [&]() -> jstring {
        return jni::toJava(env, catalog::toJson());
    });
}

}
