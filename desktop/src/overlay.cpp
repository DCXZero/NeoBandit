// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "overlay.h"

#include <QAbstractTextDocumentLayout>
#include <QFont>
#include <QImage>
#include <QPainter>
#include <QTextDocument>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

#include "gl.h"

namespace app {

void Overlay::upload(const QImage& picture, const std::string& text, int fontSize) {
    textWidth = picture.width();
    textHeight = picture.height();
    if (texture == 0) glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, textWidth, textHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.constBits());
    shown = text;
    shownSize = fontSize;
}

QImage Overlay::drawn(const std::string& text, int fontSize) {
    QFont font;
    font.setPixelSize(fontSize);
    // Digits of one width: numbers that change don't move the rest.
    font.setFeature("tnum", 1);
    const int margin = fontSize / 2;
    QTextDocument document;
    document.setDefaultFont(font);
    document.setDocumentMargin(0);
    if (text.starts_with('<')) document.setHtml(QString::fromStdString(text));
    else document.setPlainText(QString::fromStdString(text));
    QImage picture(int(std::ceil(document.size().width())) + 2 * margin, int(std::ceil(document.size().height())) + margin, QImage::Format_RGBA8888_Premultiplied);
    picture.fill(Qt::transparent);
    {
        QPainter painter(&picture);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        // Nearly black, and 10% of the game.
        painter.setBrush(QColor(6, 6, 8, 230));
        painter.drawRoundedRect(picture.rect(), fontSize * 0.3, fontSize * 0.3);
        painter.translate(margin, margin / 2);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text, QColor(240, 240, 240));
        document.documentLayout()->draw(&painter, context);
    }
    return picture;
}

void Overlay::prepare() {
    const auto compiled = [this](GLenum type, const char* source) {
        const GLuint shader = glCreateShader(type);
        const char* parts[] = {libretrodroid::glsl::header(type), source};
        glShaderSource(shader, 2, parts, nullptr);
        glCompileShader(shader);
        glAttachShader(program, shader);
        // It goes with the program.
        glDeleteShader(shader);
    };
    program = glCreateProgram();
    compiled(GL_VERTEX_SHADER, R"(
attribute vec2 corner;
varying vec2 place;
void main() {
    // The text's first row is its top; the window's is its bottom.
    place = vec2(corner.x, 1.0 - corner.y);
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
)");
    compiled(GL_FRAGMENT_SHADER, R"(
varying vec2 place;
uniform sampler2D letters;
void main() { gl_FragColor = texture2D(letters, place); }
)");
    glBindAttribLocation(program, 0, "corner");
    glLinkProgram(program);
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "letters"), 0);
    glGenVertexArrays(1, &vertices);
    glGenBuffers(1, &corners);
    glBindVertexArray(vertices);
    glBindBuffer(GL_ARRAY_BUFFER, corners);
    constexpr GLfloat SQUARE[] = {0, 0, 1, 0, 0, 1, 1, 1};
    glBufferData(GL_ARRAY_BUFFER, sizeof SQUARE, SQUARE, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
}

void Overlay::draw(const std::string& text, Place place, int width, int height) {
    if (text.empty() || width <= 0 || height <= 0) return;
    const auto number = [](GLenum name) { GLint value = 0; glGetIntegerv(name, &value); return value; };
    const GLint unit = number(GL_ACTIVE_TEXTURE);
    glActiveTexture(GL_TEXTURE0);
    const GLint bound = number(GL_TEXTURE_BINDING_2D), sampler = number(GL_SAMPLER_BINDING);
    const GLint alignment = number(GL_UNPACK_ALIGNMENT), rowLength = number(GL_UNPACK_ROW_LENGTH), unpack = number(GL_PIXEL_UNPACK_BUFFER_BINDING);
    const GLint draws = number(GL_DRAW_FRAMEBUFFER_BINDING), used = number(GL_CURRENT_PROGRAM);
    const GLint vertexArray = number(GL_VERTEX_ARRAY_BINDING), buffer = number(GL_ARRAY_BUFFER_BINDING);
    const GLint sourceColor = number(GL_BLEND_SRC_RGB), targetColor = number(GL_BLEND_DST_RGB);
    const GLint sourceAlpha = number(GL_BLEND_SRC_ALPHA), targetAlpha = number(GL_BLEND_DST_ALPHA);
    const GLint colorEquation = number(GL_BLEND_EQUATION_RGB), alphaEquation = number(GL_BLEND_EQUATION_ALPHA);
    GLint viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    GLboolean mask[4] = {};
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    // The last three aren't in the ES header: logic operations, sRGB, and the old alpha test (an error in newer contexts).
    constexpr GLenum SWITCHES[] = {GL_SCISSOR_TEST, GL_CULL_FACE, GL_DEPTH_TEST, GL_STENCIL_TEST, 0x0BF2, 0x8DB9, 0x0BC0};
    bool on[std::size(SWITCHES)];
    for (size_t i = 0; i < std::size(SWITCHES); i++) {
        on[i] = glIsEnabled(SWITCHES[i]);
        if (on[i]) glDisable(SWITCHES[i]);
    }
    const bool blends = glIsEnabled(GL_BLEND);
    while (glGetError() != GL_NO_ERROR) {}

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    if (program == 0) prepare();
    const int fontSize = std::clamp(height / lines, 12, 48);
    const bool everywhere = place == Place::Everywhere;
    if (text != shown || (fontSize != shownSize && !everywhere)) {
        if (everywhere) {
            QImage dark(1, 1, QImage::Format_RGBA8888_Premultiplied);
            dark.fill(QColor(0, 0, 0, std::clamp(int(std::atof(text.c_str()) * 255), 0, 255)));
            upload(dark, text, fontSize);
        } else {
            upload(drawn(text, fontSize), text, fontSize);
        }
    }
    const int w = everywhere ? width : textWidth, h = everywhere ? height : textHeight;
    const int edge = fontSize / 2;
    const int x = place == Place::Center ? (width - w) / 2 : place == Place::TopRight ? width - w - edge : edge;
    const int y = place == Place::Center ? (height - h) / 2 : place == Place::Bottom ? edge : height - h - edge;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(everywhere ? 0 : x, everywhere ? 0 : y, w, h);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    // The window itself stays opaque.
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUseProgram(program);
    glBindVertexArray(vertices);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindSampler(0, 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    if (!blends) glDisable(GL_BLEND);
    for (size_t i = 0; i < std::size(SWITCHES); i++) if (on[i]) glEnable(SWITCHES[i]);
    glBlendEquationSeparate(GLenum(colorEquation), GLenum(alphaEquation));
    glBlendFuncSeparate(GLenum(sourceColor), GLenum(targetColor), GLenum(sourceAlpha), GLenum(targetAlpha));
    glColorMask(mask[0], mask[1], mask[2], mask[3]);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glUseProgram(GLuint(used));
    glBindVertexArray(GLuint(vertexArray));
    glBindBuffer(GL_ARRAY_BUFFER, GLuint(buffer));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(draws));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(unpack));
    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rowLength);
    glBindSampler(0, GLuint(sampler));
    glBindTexture(GL_TEXTURE_2D, GLuint(bound));
    glActiveTexture(GLenum(unit));
}

} // namespace app
