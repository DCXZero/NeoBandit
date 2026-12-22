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

#include "gl.h"

namespace app {

bool Overlay::upload(const std::string& text, int fontSize) {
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
    textWidth = int(std::ceil(document.size().width())) + 2 * margin;
    textHeight = int(std::ceil(document.size().height())) + margin;
    QImage picture(textWidth, textHeight, QImage::Format_RGBA8888);
    picture.fill(QColor(24, 24, 28));
    {
        QPainter painter(&picture);
        painter.translate(margin, margin / 2);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text, QColor(240, 240, 240));
        document.documentLayout()->draw(&painter, context);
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
        const int edge = fontSize / 2;
        const int x = place == Place::Center ? (width - w) / 2 : place == Place::TopRight ? width - w - edge : edge;
        const int y = place == Place::Center ? (height - h) / 2 : place == Place::Bottom ? edge : height - h - edge;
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
