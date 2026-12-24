// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <qopengl.h>

class QOpenGLContext;

namespace app {

/**
 * Keeps OpenGL's delay low, as RetroArch's "hard GPU sync": drivers let the app draw several pictures
 * ahead of the screen, each showing what was pressed long before. With this only one waits.
 */
class FrameQueue {
public:
    /** With a new context. */
    void start(const QOpenGLContext& context);
    /** After each picture is given to the screen: until the one before it is done. */
    void shown();

private:
    using Fence = struct OpaqueFence*;
    Fence (QOPENGLF_APIENTRYP fenceSync)(GLenum condition, GLbitfield flags) = nullptr;
    GLenum (QOPENGLF_APIENTRYP clientWaitSync)(Fence fence, GLbitfield flags, quint64 nanoseconds) = nullptr;
    void (QOPENGLF_APIENTRYP deleteSync)(Fence fence) = nullptr;
    /** Of the last picture. */
    Fence last = nullptr;
};

} // namespace app
