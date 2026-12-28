// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: helpers for the JNI bridge to the shared C++ logic.

#ifndef LEMUROID_JNIUTILS_H
#define LEMUROID_JNIUTILS_H

#include <jni.h>
#include <exception>
#include <new>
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

/** Throws a Java exception of [className] (e.g. "java/lang/RuntimeException"). */
void throwJava(JNIEnv* env, const char* className, const char* message);

/**
 * Runs [body] and returns its result. A C++ exception must not leave a JNI call (the app would
 * abort): it becomes a Java exception (OutOfMemoryError for an allocation that failed) and
 * [fallback] is returned.
 */
template <typename R, typename F>
R guarded(JNIEnv* env, R fallback, F&& body) noexcept {
    try {
        return body();
    } catch (const std::bad_alloc&) {
        throwJava(env, "java/lang/OutOfMemoryError", "Out of memory in the shared C++ library");
    } catch (const std::exception& e) {
        throwJava(env, "java/lang/RuntimeException", e.what());
    } catch (...) {
        throwJava(env, "java/lang/RuntimeException", "Error in the shared C++ library");
    }
    return fallback;
}

/** A Java String[] as UTF-8 texts (null elements as empty texts; empty for null). */
std::vector<std::string> stringsFromJava(JNIEnv* env, jobjectArray array);
/** UTF-8 texts as a Java String[]. */
jobjectArray stringsToJava(JNIEnv* env, const std::vector<std::string>& values);
/** The same, with null for those that are missing. */
jobjectArray optionalStringsToJava(JNIEnv* env, const std::vector<std::optional<std::string>>& values);
/** A Java int[] as ints (empty for null). */
std::vector<int> intsFromJava(JNIEnv* env, jintArray array);
/** Ints as a Java int[]. */
jintArray intsToJava(JNIEnv* env, const std::vector<int>& values);

}

#endif //LEMUROID_JNIUTILS_H
