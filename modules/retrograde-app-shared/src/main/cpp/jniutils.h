// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: helpers for the JNI bridge to the shared C++ logic.

#ifndef LEMUROID_JNIUTILS_H
#define LEMUROID_JNIUTILS_H

#include <jni.h>
#include <optional>
#include <string>

namespace lemuroid::jni {

/** A Java string from UTF-8 text (any characters, NUL included). */
jstring toJava(JNIEnv* env, const std::string& text);
jstring toJava(JNIEnv* env, const std::optional<std::string>& text);

/** UTF-8 text from a Java string (empty for null). */
std::string fromJava(JNIEnv* env, jstring text);

}

#endif //LEMUROID_JNIUTILS_H
