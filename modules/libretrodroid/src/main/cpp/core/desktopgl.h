/*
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

#ifndef LIBRETRODROID_DESKTOPGL_H
#define LIBRETRODROID_DESKTOPGL_H

// NeoBandit: desktop OpenGL (Windows, Linux). The engine uses functions and constants that OpenGL ES 3
// and desktop OpenGL share, so the ES header describes them; the driver's functions are looked up when
// the graphics context is made (Windows only links OpenGL 1.1).
//
// The context is the kind the core asks for (Environment::wantsCoreProfile): most work in a
// compatibility one, but some draw nothing in it (N64's GLideN64, which doesn't use vertex attribute 0).
#define GL_GLES_PROTOTYPES 0
#include <GLES3/gl3.h>

namespace libretrodroid::desktopgl {

/** Looks up every function (platform::glProcAddress). Throws if the driver lacks one. */
void load();

} // namespace libretrodroid::desktopgl

// The functions core/ and the desktop apps use: add new ones here.
#define LEMUROID_GL_FUNCTIONS(X) \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) \
    X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation) \
    X(PFNGLBINDBUFFERPROC, glBindBuffer) \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
    X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) \
    X(PFNGLBINDSAMPLERPROC, glBindSampler) \
    X(PFNGLBINDTEXTUREPROC, glBindTexture) \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    X(PFNGLBLENDEQUATIONSEPARATEPROC, glBlendEquationSeparate) \
    X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate) \
    X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) \
    X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
    X(PFNGLCLEARPROC, glClear) \
    X(PFNGLCLEARCOLORPROC, glClearColor) \
    X(PFNGLCOLORMASKPROC, glColorMask) \
    X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLCREATESHADERPROC, glCreateShader) \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) \
    X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) \
    X(PFNGLDELETESHADERPROC, glDeleteShader) \
    X(PFNGLDELETETEXTURESPROC, glDeleteTextures) \
    X(PFNGLDISABLEPROC, glDisable) \
    X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays) \
    X(PFNGLDRAWELEMENTSPROC, glDrawElements) \
    X(PFNGLENABLEPROC, glEnable) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLFINISHPROC, glFinish) \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
    X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) \
    X(PFNGLGENTEXTURESPROC, glGenTextures) \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) \
    X(PFNGLGETATTRIBLOCATIONPROC, glGetAttribLocation) \
    X(PFNGLGETBOOLEANVPROC, glGetBooleanv) \
    X(PFNGLGETERRORPROC, glGetError) \
    X(PFNGLGETFLOATVPROC, glGetFloatv) \
    X(PFNGLGETINTEGERVPROC, glGetIntegerv) \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
    X(PFNGLGETSTRINGPROC, glGetString) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
    X(PFNGLGETVERTEXATTRIBPOINTERVPROC, glGetVertexAttribPointerv) \
    X(PFNGLGETVERTEXATTRIBIVPROC, glGetVertexAttribiv) \
    X(PFNGLISENABLEDPROC, glIsEnabled) \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei) \
    X(PFNGLREADPIXELSPROC, glReadPixels) \
    X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage) \
    X(PFNGLSCISSORPROC, glScissor) \
    X(PFNGLSHADERSOURCEPROC, glShaderSource) \
    X(PFNGLTEXIMAGE2DPROC, glTexImage2D) \
    X(PFNGLTEXPARAMETERIPROC, glTexParameteri) \
    X(PFNGLTEXSTORAGE2DPROC, glTexStorage2D) \
    X(PFNGLTEXSUBIMAGE2DPROC, glTexSubImage2D) \
    X(PFNGLUNIFORM1FPROC, glUniform1f) \
    X(PFNGLUNIFORM1IPROC, glUniform1i) \
    X(PFNGLUNIFORM2FPROC, glUniform2f) \
    X(PFNGLUNIFORM4FPROC, glUniform4f) \
    X(PFNGLUSEPROGRAMPROC, glUseProgram) \
    X(PFNGLVERTEXATTRIBIPOINTERPROC, glVertexAttribIPointer) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
    X(PFNGLVIEWPORTPROC, glViewport)

#define LEMUROID_GL_DECLARE(type, name) extern type lemuroid_##name;
LEMUROID_GL_FUNCTIONS(LEMUROID_GL_DECLARE)
#undef LEMUROID_GL_DECLARE

#define glActiveTexture lemuroid_glActiveTexture
#define glAttachShader lemuroid_glAttachShader
#define glBindAttribLocation lemuroid_glBindAttribLocation
#define glBindBuffer lemuroid_glBindBuffer
#define glBindFramebuffer lemuroid_glBindFramebuffer
#define glBindRenderbuffer lemuroid_glBindRenderbuffer
#define glBindSampler lemuroid_glBindSampler
#define glBindTexture lemuroid_glBindTexture
#define glBindVertexArray lemuroid_glBindVertexArray
#define glBlendEquationSeparate lemuroid_glBlendEquationSeparate
#define glBlendFuncSeparate lemuroid_glBlendFuncSeparate
#define glBlitFramebuffer lemuroid_glBlitFramebuffer
#define glBufferData lemuroid_glBufferData
#define glCheckFramebufferStatus lemuroid_glCheckFramebufferStatus
#define glClear lemuroid_glClear
#define glClearColor lemuroid_glClearColor
#define glColorMask lemuroid_glColorMask
#define glCompileShader lemuroid_glCompileShader
#define glCreateProgram lemuroid_glCreateProgram
#define glCreateShader lemuroid_glCreateShader
#define glDeleteFramebuffers lemuroid_glDeleteFramebuffers
#define glDeleteProgram lemuroid_glDeleteProgram
#define glDeleteRenderbuffers lemuroid_glDeleteRenderbuffers
#define glDeleteShader lemuroid_glDeleteShader
#define glDeleteTextures lemuroid_glDeleteTextures
#define glDisable lemuroid_glDisable
#define glDisableVertexAttribArray lemuroid_glDisableVertexAttribArray
#define glDrawArrays lemuroid_glDrawArrays
#define glDrawElements lemuroid_glDrawElements
#define glEnable lemuroid_glEnable
#define glEnableVertexAttribArray lemuroid_glEnableVertexAttribArray
#define glFinish lemuroid_glFinish
#define glFramebufferRenderbuffer lemuroid_glFramebufferRenderbuffer
#define glFramebufferTexture2D lemuroid_glFramebufferTexture2D
#define glGenBuffers lemuroid_glGenBuffers
#define glGenFramebuffers lemuroid_glGenFramebuffers
#define glGenRenderbuffers lemuroid_glGenRenderbuffers
#define glGenTextures lemuroid_glGenTextures
#define glGenVertexArrays lemuroid_glGenVertexArrays
#define glGetAttribLocation lemuroid_glGetAttribLocation
#define glGetBooleanv lemuroid_glGetBooleanv
#define glGetError lemuroid_glGetError
#define glGetFloatv lemuroid_glGetFloatv
#define glGetIntegerv lemuroid_glGetIntegerv
#define glGetProgramInfoLog lemuroid_glGetProgramInfoLog
#define glGetProgramiv lemuroid_glGetProgramiv
#define glGetShaderInfoLog lemuroid_glGetShaderInfoLog
#define glGetShaderiv lemuroid_glGetShaderiv
#define glGetString lemuroid_glGetString
#define glGetUniformLocation lemuroid_glGetUniformLocation
#define glGetVertexAttribPointerv lemuroid_glGetVertexAttribPointerv
#define glGetVertexAttribiv lemuroid_glGetVertexAttribiv
#define glIsEnabled lemuroid_glIsEnabled
#define glLinkProgram lemuroid_glLinkProgram
#define glPixelStorei lemuroid_glPixelStorei
#define glReadPixels lemuroid_glReadPixels
#define glRenderbufferStorage lemuroid_glRenderbufferStorage
#define glScissor lemuroid_glScissor
#define glShaderSource lemuroid_glShaderSource
#define glTexImage2D lemuroid_glTexImage2D
#define glTexParameteri lemuroid_glTexParameteri
#define glTexStorage2D lemuroid_glTexStorage2D
#define glTexSubImage2D lemuroid_glTexSubImage2D
#define glUniform1f lemuroid_glUniform1f
#define glUniform1i lemuroid_glUniform1i
#define glUniform2f lemuroid_glUniform2f
#define glUniform4f lemuroid_glUniform4f
#define glUseProgram lemuroid_glUseProgram
#define glVertexAttribIPointer lemuroid_glVertexAttribIPointer
#define glVertexAttribPointer lemuroid_glVertexAttribPointer
#define glViewport lemuroid_glViewport

#endif //LIBRETRODROID_DESKTOPGL_H
