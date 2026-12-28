// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: JNI bridge for library/patches (Kotlin: lib.nativelib.NativePatches).

#include <jni.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <fstream>
#include <optional>
#include <vector>

#include "jniutils.h"
#include "library/patches.h"

using namespace lemuroid;

namespace {

/** The whole file, wherever it was being read. Nothing if it can't be read, or is too big to patch. */
std::optional<std::vector<uint8_t>> contentsOf(int file) {
    struct stat about {};
    if (fstat(file, &about) != 0 || about.st_size < 0 || static_cast<uint64_t>(about.st_size) > patches::MAX_SIZE) return std::nullopt;
    std::vector<uint8_t> data(static_cast<size_t>(about.st_size));
    size_t done = 0;
    while (done < data.size()) {
        const auto read = pread(file, data.data() + done, data.size() - done, static_cast<off_t>(done));
        if (read < 0 && errno == EINTR) continue;
        if (read <= 0) return std::nullopt;
        done += static_cast<size_t>(read);
    }
    return data;
}

constexpr jint APPLIED = 0, NOT_NEEDED = 1, UNUSABLE = 2;

} // namespace

extern "C" {

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativePatches_nativeCanPatch(JNIEnv* env, jclass, jstring fileName) {
    return jni::guarded(env, jboolean(JNI_FALSE), [&] { return static_cast<jboolean>(patches::canPatch(jni::fromJava(env, fileName))); });
}

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativePatches_nativePatchNames(JNIEnv* env, jclass, jstring fileName) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&] { return jni::stringsToJava(env, patches::patchNames(jni::fromJava(env, fileName))); });
}

/** Writes the patched game to [target]. */
JNIEXPORT jint JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativePatches_nativeApply(
    JNIEnv* env, jclass, jint gameFile, jint patchFile, jstring target
) {
    return jni::guarded(env, UNUSABLE, [&] {
        auto game = contentsOf(gameFile);
        const auto patch = contentsOf(patchFile);
        if (!game || !patch) return UNUSABLE;
        const auto result = patches::applyPatch(*game, *patch);
        if (result == patches::Result::AlreadyApplied) return NOT_NEEDED;
        if (result != patches::Result::Applied) return UNUSABLE;
        std::ofstream file(jni::fromJava(env, target), std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(game->data()), static_cast<std::streamsize>(game->size()));
        file.close();
        return file.fail() ? UNUSABLE : APPLIED;
    });
}

}
