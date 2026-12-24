// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "framequeue.h"

#include <QOpenGLContext>

#include <utility>

namespace app {

void FrameQueue::start(const QOpenGLContext& context) {
    // Those of the old context went with it.
    last = nullptr;
    const auto find = [&context](auto& function, const char* name) { function = reinterpret_cast<std::decay_t<decltype(function)>>(context.getProcAddress(name)); };
    find(fenceSync, "glFenceSync");
    find(clientWaitSync, "glClientWaitSync");
    find(deleteSync, "glDeleteSync");
    // Before OpenGL 3.2.
    const auto [major, minor] = context.format().version();
    const bool has = std::pair(major, minor) >= std::pair(3, 2) || context.hasExtension("GL_ARB_sync");
    if (!has || clientWaitSync == nullptr || deleteSync == nullptr) fenceSync = nullptr;
}

void FrameQueue::shown() {
    if (fenceSync == nullptr) return;
    constexpr GLenum COMMANDS_DONE = 0x9117;
    constexpr GLbitfield FLUSH = 1;
    // Not forever: the driver may have crashed.
    constexpr quint64 WAIT = 100'000'000;
    const auto before = std::exchange(last, fenceSync(COMMANDS_DONE, 0));
    if (before == nullptr) return;
    clientWaitSync(before, FLUSH, WAIT);
    deleteSync(before);
}

} // namespace app
