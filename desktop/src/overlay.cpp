// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "overlay.h"

#include <QFont>
#include <QFontMetrics>
#include <QImage>
#include <QPainter>

#include <algorithm>

#include "gl.h"

namespace app {

bool Overlay::upload(const std::string& text, int fontSize) {
    QFont font;
    font.setPixelSize(fontSize);
    const auto shownText = QString::fromStdString(text);
    const int margin = fontSize / 2;
    const auto bounds = QFontMetrics(font).boundingRect(QRect(0, 0, 10000, 10000), Qt::AlignLeft | Qt::AlignTop, shownText);
    textWidth = bounds.width() + 2 * margin;
    textHeight = bounds.height() + margin;
    QImage picture(textWidth, textHeight, QImage::Format_RGBA8888);
    picture.fill(QColor(24, 24, 28));
    {
        QPainter painter(&picture);
        painter.setFont(font);
        painter.setPen(QColor(240, 240, 240));
        painter.drawText(QRect(margin, margin / 2, bounds.width() + 1, bounds.height() + 1), Qt::AlignLeft | Qt::AlignTop, shownText);
    }
    if (texture == 0) {
        glGenTextures(1, &texture);
        glGenFramebuffers(1, &framebuffer);
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, textWidth, textHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.constBits());
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    shown = text;
    shownSize = fontSize;
    return true;
}

void Overlay::draw(const std::string& text, Place place, int width, int height) {
    if (text.empty() || width <= 0 || height <= 0) return;
    GLint unit = 0, bound = 0, alignment = 0, rowLength = 0, unpack = 0, reads = 0, draws = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &rowLength);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &reads);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draws);
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST);

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    const int fontSize = std::clamp(height / 32, 14, 48);
    if ((text == shown && fontSize == shownSize) || upload(text, fontSize)) {
        const int w = textWidth, h = textHeight;
        const int x = place == Place::Center ? (width - w) / 2 : fontSize / 2;
        const int y = place == Place::Center ? (height - h) / 2 : fontSize / 2;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        // The text's first row is its top; the window's is its bottom.
        glBlitFramebuffer(0, 0, textWidth, textHeight, x, y + h, x + w, y, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }

    if (scissor) glEnable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(reads));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(draws));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(unpack));
    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rowLength);
    glBindTexture(GL_TEXTURE_2D, GLuint(bound));
    glActiveTexture(GLenum(unit));
}

} // namespace app
