// SPDX-License-Identifier: GPL-3.0-or-later

#include "jniutils.h"

#include <cstdint>
#include <vector>

namespace lemuroid::jni {

jstring toJava(JNIEnv* env, const std::string& text) {
    // Through UTF-16: NewStringUTF wants "modified UTF-8", which can't hold NUL or 4-byte characters.
    std::vector<jchar> utf16;
    utf16.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        auto c = static_cast<unsigned char>(text[i]);
        uint32_t codePoint;
        size_t length;
        if (c < 0x80) { codePoint = c; length = 1; }
        else if ((c >> 5) == 0x6) { codePoint = c & 0x1F; length = 2; }
        else if ((c >> 4) == 0xE) { codePoint = c & 0x0F; length = 3; }
        else if ((c >> 3) == 0x1E) { codePoint = c & 0x07; length = 4; }
        else { utf16.push_back(0xFFFD); i++; continue; }

        if (i + length > text.size()) { utf16.push_back(0xFFFD); break; }
        bool valid = true;
        for (size_t j = 1; j < length; j++) {
            auto next = static_cast<unsigned char>(text[i + j]);
            if ((next >> 6) != 0x2) { valid = false; break; }
            codePoint = (codePoint << 6) | (next & 0x3F);
        }
        if (!valid) { utf16.push_back(0xFFFD); i++; continue; }
        i += length;

        if (codePoint >= 0x10000) {
            codePoint -= 0x10000;
            utf16.push_back(static_cast<jchar>(0xD800 + (codePoint >> 10)));
            utf16.push_back(static_cast<jchar>(0xDC00 + (codePoint & 0x3FF)));
        } else {
            utf16.push_back(static_cast<jchar>(codePoint));
        }
    }
    return env->NewString(utf16.data(), static_cast<jsize>(utf16.size()));
}

jstring toJava(JNIEnv* env, const std::optional<std::string>& text) {
    return text.has_value() ? toJava(env, *text) : nullptr;
}

std::string fromJava(JNIEnv* env, jstring text) {
    if (text == nullptr) return "";
    const jsize length = env->GetStringLength(text);
    const jchar* chars = env->GetStringChars(text, nullptr);
    if (chars == nullptr) return ""; // OutOfMemoryError pending
    std::string result;
    result.reserve(length);
    for (jsize i = 0; i < length; i++) {
        uint32_t codePoint = chars[i];
        if (codePoint >= 0xD800 && codePoint <= 0xDBFF && i + 1 < length &&
            chars[i + 1] >= 0xDC00 && chars[i + 1] <= 0xDFFF) {
            codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (chars[i + 1] - 0xDC00);
            i++;
        } else if (codePoint >= 0xD800 && codePoint <= 0xDFFF) {
            codePoint = 0xFFFD;
        }
        if (codePoint < 0x80) {
            result.push_back(static_cast<char>(codePoint));
        } else if (codePoint < 0x800) {
            result.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
            result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        } else if (codePoint < 0x10000) {
            result.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
            result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        } else {
            result.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
            result.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
    }
    env->ReleaseStringChars(text, chars);
    return result;
}

std::optional<std::string> optionalFromJava(JNIEnv* env, jstring text) {
    if (text == nullptr) return std::nullopt;
    return fromJava(env, text);
}

std::vector<std::string> stringsFromJava(JNIEnv* env, jobjectArray array) {
    std::vector<std::string> result;
    if (array == nullptr) return result;
    jsize count = env->GetArrayLength(array);
    result.reserve(count);
    for (jsize i = 0; i < count; i++) {
        auto text = static_cast<jstring>(env->GetObjectArrayElement(array, i));
        result.push_back(fromJava(env, text));
        if (text != nullptr) env->DeleteLocalRef(text);
    }
    return result;
}

jobjectArray stringsToJava(JNIEnv* env, const std::vector<std::string>& values) {
    jclass stringClass = env->FindClass("java/lang/String");
    jobjectArray result = env->NewObjectArray(static_cast<jsize>(values.size()), stringClass, nullptr);
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    for (size_t i = 0; i < values.size(); i++) {
        jstring text = toJava(env, values[i]);
        env->SetObjectArrayElement(result, static_cast<jsize>(i), text);
        env->DeleteLocalRef(text);
    }
    env->DeleteLocalRef(stringClass);
    return result;
}

jobjectArray optionalStringsToJava(JNIEnv* env, const std::vector<std::optional<std::string>>& values) {
    jclass stringClass = env->FindClass("java/lang/String");
    jobjectArray result = env->NewObjectArray(static_cast<jsize>(values.size()), stringClass, nullptr);
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    for (size_t i = 0; i < values.size(); i++) {
        if (!values[i]) continue;
        jstring text = toJava(env, *values[i]);
        env->SetObjectArrayElement(result, static_cast<jsize>(i), text);
        env->DeleteLocalRef(text);
    }
    env->DeleteLocalRef(stringClass);
    return result;
}

std::vector<int> intsFromJava(JNIEnv* env, jintArray array) {
    std::vector<int> result;
    if (array == nullptr) return result;
    jsize count = env->GetArrayLength(array);
    result.resize(count);
    if (count > 0) env->GetIntArrayRegion(array, 0, count, reinterpret_cast<jint*>(result.data()));
    return result;
}

jintArray intsToJava(JNIEnv* env, const std::vector<int>& values) {
    jintArray result = env->NewIntArray(static_cast<jsize>(values.size()));
    if (result == nullptr) return nullptr; // OutOfMemoryError pending
    if (!values.empty()) env->SetIntArrayRegion(result, 0, static_cast<jsize>(values.size()), reinterpret_cast<const jint*>(values.data()));
    return result;
}

void throwJava(JNIEnv* env, const char* className, const char* message) {
    if (env->ExceptionCheck()) return;
    jclass type = env->FindClass(className);
    if (type == nullptr) return;
    env->ThrowNew(type, message);
    env->DeleteLocalRef(type);
}

}
