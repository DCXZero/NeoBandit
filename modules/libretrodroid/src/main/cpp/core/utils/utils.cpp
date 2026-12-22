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

#include <cerrno>
#include <fstream>
#include <memory>
#ifndef _WIN32
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#else
#include <filesystem>
#endif
#include <stdexcept>
#include <cstring>
#include <strings.h>

#include "utils.h"
#include "../log.h"

namespace libretrodroid {

Utils::ReadResult Utils::readFileAsBytes(const std::string &filePath) {
    // Lemuroid-S: a missing or unreadable file is an error, not a huge or half-empty game.
#ifdef _WIN32
    // Paths are UTF-8 everywhere in the engine.
    std::ifstream fileStream(std::filesystem::path(std::u8string(filePath.begin(), filePath.end())), std::ios::binary | std::ios::ate);
#else
    std::ifstream fileStream(filePath, std::ios::binary | std::ios::ate);
#endif
    const std::streamoff size = fileStream ? static_cast<std::streamoff>(fileStream.tellg()) : -1;
    if (size < 0) throw std::runtime_error("Cannot open game file");

    auto bytes = std::make_unique<char[]>(static_cast<size_t>(size) + 1);
    fileStream.seekg(0, std::ios::beg);
    if (size > 0 && !fileStream.read(bytes.get(), size)) throw std::runtime_error("Cannot read game file");

    return ReadResult { static_cast<size_t>(size), bytes.release() };
}

// File descriptors: how Android hands over files.
#ifndef _WIN32
Utils::ReadResult Utils::readFileAsBytes(const int fileDescriptor) {
    FILE* file = fdopen(fileDescriptor, "r");
    if (file == nullptr) {
        close(fileDescriptor);
        throw std::runtime_error("Cannot open game file");
    }
    size_t size;
    try {
        size = getFileSize(file);
    } catch (...) {
        fclose(file);
        throw;
    }

    char* bytes = new char[size];
    size_t read = fread(bytes, sizeof(char), size, file);
    // fclose also closes the descriptor (closing only the descriptor leaked the FILE).
    fclose(file);
    if (read != size) {
        delete[] bytes;
        throw std::runtime_error("Cannot read game file");
    }
    return ReadResult { size, bytes };
}

Utils::ReadResult Utils::readFileDescriptorContents(const int fileDescriptor) {
    struct stat info {};
    if (fstat(fileDescriptor, &info) != 0 || info.st_size < 0) {
        throw std::runtime_error("Cannot read game file size");
    }
    size_t size = static_cast<size_t>(info.st_size);
    char* bytes = new char[size > 0 ? size : 1];
    size_t done = 0;
    while (done < size) {
        ssize_t count = pread(fileDescriptor, bytes + done, size - done, static_cast<off_t>(done));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            delete[] bytes;
            throw std::runtime_error("Cannot read game file");
        }
        done += static_cast<size_t>(count);
    }
    return ReadResult { size, bytes };
}

bool Utils::copyFileDescriptorToPath(const int fileDescriptor, const std::string& path) {
    int output = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (output < 0) return false;
    char buffer[1 << 16];
    off_t offset = 0;
    bool ok = true;
    while (true) {
        ssize_t count = pread(fileDescriptor, buffer, sizeof(buffer), offset);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) { ok = false; break; }
        if (count == 0) break;
        ssize_t written = 0;
        while (written < count) {
            ssize_t w = write(output, buffer + written, static_cast<size_t>(count - written));
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) { ok = false; break; }
            written += w;
        }
        if (!ok) break;
        offset += count;
    }
    // A full disk may only show when closing.
    if (close(output) != 0) ok = false;
    return ok;
}
#endif

bool Utils::hasExtension(const char* extensions, const std::string& extension) {
    if (extensions == nullptr) return false;
    std::string list = extensions;
    size_t start = 0;
    while (start <= list.size()) {
        size_t end = list.find('|', start);
        if (end == std::string::npos) end = list.size();
        std::string item = list.substr(start, end - start);
        if (strcasecmp(item.c_str(), extension.c_str()) == 0) return true;
        start = end + 1;
    }
    return false;
}

size_t Utils::getFileSize(FILE* file) {
    // Lemuroid-S: a file whose size can't be read (seek or tell failing) is an error, not a huge size.
    if (fseek(file, 0, SEEK_END) != 0) throw std::runtime_error("Cannot seek game file");
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) throw std::runtime_error("Cannot read game file size");
    return (size_t) size;
}

const char* Utils::cloneToCString(const std::string &input) {
    char* result = new char[input.length() + 1];
    std::memcpy(result, input.c_str(), input.length() + 1);
    return result;
}

} //namespace libretrodroid