// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: helpers for the JNI bridge to the shared C++ logic.

#ifndef LEMUROID_JNIUTILS_H
#define LEMUROID_JNIUTILS_H

#include <jni.h>
#include <optional>
#include <string>
#include <vector>

namespace lemuroid::jni {

/** A Java string from UTF-8 text (any characters, NUL included). */
jstring toJava(JNIEnv* env, const std::string& text);
jstring toJava(JNIEnv* env, const std::optional<std::string>& text);

/** UTF-8 text from a Java string (empty for null). */
std::string fromJava(JNIEnv* env, jstring text);
/** UTF-8 text from a Java string; nothing for null. */
std::optional<std::string> optionalFromJava(JNIEnv* env, jstring text);

/** A Java String[] as UTF-8 texts (null elements as empty texts; empty for null). */
std::vector<std::string> stringsFromJava(JNIEnv* env, jobjectArray array);
/** UTF-8 texts as a Java String[]. */
jobjectArray stringsToJava(JNIEnv* env, const std::vector<std::string>& values);
/** A Java int[] as ints (empty for null). */
std::vector<int> intsFromJava(JNIEnv* env, jintArray array);
/** Ints as a Java int[]. */
jintArray intsToJava(JNIEnv* env, const std::vector<int>& values);

}

#endif //LEMUROID_JNIUTILS_H
