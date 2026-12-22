/*
 *     Copyright (C) 2019  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef LIBRETRODROID_LOG_H
#define LIBRETRODROID_LOG_H

#include <cstdarg>
#include <cstdio>

#include "platform.h"

#define MODULE_NAME "libretrodroid"

#define VERBOSE_LOGGING false
#define GLES_LOGGING false

// MinGW checks formats against Windows' old printf unless told that the standard one is used.
#ifdef __MINGW_PRINTF_FORMAT
#define LEMUROID_PRINTF __MINGW_PRINTF_FORMAT
#else
#define LEMUROID_PRINTF printf
#endif

namespace libretrodroid {

/** Lemuroid-S: printf-style logging through the platform (logcat on Android, stderr elsewhere). */
inline void logf(platform::LogLevel level, const char* format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(LEMUROID_PRINTF, 2, 3)))
#endif
;

inline void logf(platform::LogLevel level, const char* format, ...) {
    va_list args;
    va_start(args, format);
    platform::log(level, MODULE_NAME, format, args);
    va_end(args);
}

} // namespace libretrodroid

#if VERBOSE_LOGGING
#define LOGV(...) ::libretrodroid::logf(::libretrodroid::platform::LogLevel::Debug, __VA_ARGS__)
#define LOGD(...) ::libretrodroid::logf(::libretrodroid::platform::LogLevel::Debug, __VA_ARGS__)
#else
#define LOGV(...)
#define LOGD(...)
#endif

#define LOGI(...) ::libretrodroid::logf(::libretrodroid::platform::LogLevel::Info, __VA_ARGS__)
#define LOGW(...) ::libretrodroid::logf(::libretrodroid::platform::LogLevel::Warn, __VA_ARGS__)
#define LOGE(...) ::libretrodroid::logf(::libretrodroid::platform::LogLevel::Error, __VA_ARGS__)
#define LOGF(...) ::libretrodroid::logf(::libretrodroid::platform::LogLevel::Error, __VA_ARGS__)

#if GLES_LOGGING

#include "gl.h"

static void MessageCallback(
    GLenum source,
    GLenum type,
    GLuint id,
    GLenum severity,
    GLsizei length,
    const GLchar* message,
    const void* userParam
) {
    if (type == 0x824C /* GL_DEBUG_TYPE_ERROR */) {
        LOGE("GL CALLBACK: \"** GL ERROR **\" type = 0x%x, severity = 0x%x, message = %s\n",
             type,
             severity,
             message);
    }
}

static inline bool initializeGLESLogCallbackIfNeeded() {
    auto debugCallback = (void (*)(void *, void *)) ::libretrodroid::platform::glProcAddress("glDebugMessageCallback");
    if (debugCallback) {
        glEnable(0x92E0 /* GL_DEBUG_OUTPUT */);
        debugCallback((void*) MessageCallback, nullptr);
    }
    return true;
}

#else

static inline bool initializeGLESLogCallbackIfNeeded() {
    return false;
}

#endif

#endif //LIBRETRODROID_LOG_H
