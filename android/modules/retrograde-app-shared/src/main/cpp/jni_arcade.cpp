// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: JNI bridge for library/arcade (Kotlin: lib.nativelib.NativeArcade).

#include <jni.h>
#include <sys/stat.h>
#include <unistd.h>

#include <array>
#include <streambuf>

#include "jniutils.h"
#include "library/arcade.h"

using namespace lemuroid;

namespace {

/** Reads an open file, which may have no path the app can open. It stays open. */
class OpenFile : public std::streambuf {
public:
    explicit OpenFile(int fd) : fd(fd) {
        struct stat about {};
        if (fstat(fd, &about) == 0) size = about.st_size;
    }

protected:
    int_type underflow() override {
        const auto count = pread(fd, buffer.data(), buffer.size(), next);
        if (count <= 0) return traits_type::eof();
        next += count;
        setg(buffer.data(), buffer.data(), buffer.data() + count);
        return traits_type::to_int_type(buffer[0]);
    }

    pos_type seekoff(off_type offset, std::ios_base::seekdir from, std::ios_base::openmode) override {
        const off_type now = next - (egptr() - gptr());
        const off_type to = offset + (from == std::ios_base::beg ? 0 : from == std::ios_base::cur ? now : size);
        if (to < 0) return pos_type(off_type(-1));
        next = to;
        setg(nullptr, nullptr, nullptr);
        return pos_type(to);
    }

    pos_type seekpos(pos_type position, std::ios_base::openmode mode) override { return seekoff(off_type(position), std::ios_base::beg, mode); }

private:
    int fd;
    /** Where the bytes after those in the buffer are. */
    off_type next = 0, size = 0;
    std::array<char, 16 * 1024> buffer {};
};

const arcade::BiosSet* biosOf(JNIEnv* env, jstring system, jstring fileName) {
    const auto romset = arcade::find(jni::fromJava(env, system), jni::fromJava(env, fileName));
    return romset ? romset->bios : nullptr;
}

}

extern "C" {

/** { parent or empty, BIOS or empty, zips... } or null. */
JNIEXPORT jobjectArray JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeArcade_nativeFind(
    JNIEnv* env, jclass, jstring system, jstring fileName
) {
    return jni::guarded(env, static_cast<jobjectArray>(nullptr), [&]() -> jobjectArray {
        const auto romset = arcade::find(jni::fromJava(env, system), jni::fromJava(env, fileName));
        if (!romset) return nullptr;
        std::vector<std::string> values {romset->parent, romset->bios != nullptr ? romset->bios->name : ""};
        values.insert(values.end(), romset->zips.begin(), romset->zips.end());
        return jni::stringsToJava(env, values);
    });
}

/** The zip open as [fd] has the BIOS that the game needs. */
JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeArcade_nativeHasBios(
    JNIEnv* env, jclass, jstring system, jstring fileName, jint fd
) {
    return jni::guarded(env, static_cast<jboolean>(JNI_FALSE), [&]() -> jboolean {
        const auto* bios = biosOf(env, system, fileName);
        if (bios == nullptr) return JNI_FALSE;
        OpenFile file(fd);
        std::istream zip(&file);
        return arcade::has(zip, *bios) ? JNI_TRUE : JNI_FALSE;
    });
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_lemuroid_lib_nativelib_NativeArcade_nativeIsBiosInSystemFolder(
    JNIEnv* env, jclass, jstring system, jstring fileName, jstring systemDirectory
) {
    return jni::guarded(env, static_cast<jboolean>(JNI_FALSE), [&]() -> jboolean {
        const auto* bios = biosOf(env, system, fileName);
        if (bios == nullptr) return JNI_FALSE;
        return arcade::inSystemFolder(jni::fromJava(env, system), jni::fromJava(env, systemDirectory), *bios) ? JNI_TRUE : JNI_FALSE;
    });
}

}
