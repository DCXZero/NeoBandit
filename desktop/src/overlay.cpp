// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "overlay.h"

#include <QAbstractTextDocumentLayout>
#include <QFont>
#include <QFontMetrics>
#include <QImage>
#include <QPainter>
#include <QTextBlock>
#include <QTextDocument>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "theme.h"

namespace app {

static const QString LINE = QChar(0x2500);

QImage Overlay::drawn(const Notice& notice, int fontSize) {
    QFont font;
    font.setPixelSize(fontSize);
    // Digits of one width: numbers that change don't move the rest.
    font.setFeature("tnum", 1);
    const bool table = notice.text.starts_with('<');
    if (!table) font.setWeight(QFont::Medium);
    QTextDocument document;
    document.setDefaultFont(font);
    document.setDocumentMargin(0);
    if (table) {
        // A width given as {text} is that text's.
        auto html = QString::fromStdString(notice.text);
        for (auto start = html.indexOf('{'); start >= 0; start = html.indexOf('{', start)) {
            const auto length = html.indexOf('}', start) - start + 1;
            if (length <= 0) break;
            html.replace(start, length, QString::number(QFontMetrics(font).horizontalAdvance(html.mid(start + 1, length - 2))));
        }
        // Between a table's rows: a low one, for a line in it.
        html.replace("<hr>", QString("<tr><td colspan=\"3\"><span style=\"font-size:%1px;color:transparent\">%2</span></td></tr>").arg(fontSize * 2 / 5).arg(LINE));
        document.setHtml(html);
    } else {
        document.setPlainText(QString::fromStdString(notice.text));
    }
    const int textWidth = int(std::ceil(document.size().width())), textHeight = int(std::ceil(document.size().height()));
    const int side = table ? fontSize / 2 : fontSize * 7 / 10, above = table ? fontSize / 4 : fontSize / 2;
    const int iconSize = notice.icon.empty() ? 0 : fontSize * 13 / 10, gap = iconSize > 0 && textWidth > 0 ? fontSize / 2 : 0;
    const int inside = std::max(textHeight, iconSize);
    QImage picture(iconSize + gap + textWidth + 2 * side, inside + 2 * above, QImage::Format_RGBA8888_Premultiplied);
    picture.fill(Qt::transparent);
    {
        QPainter painter(&picture);
        painter.setRenderHint(QPainter::Antialiasing);
        // Tailwind CSS's neutral-950, and 10% of the game; the edge keeps it apart from a dark one.
        const qreal line = std::max(1, fontSize / 16), corner = fontSize * 0.4;
        painter.setPen(QPen(QColor(255, 255, 255, 36), line));
        painter.setBrush(QColor(10, 10, 10, 230));
        painter.drawRoundedRect(QRectF(picture.rect()).adjusted(line / 2, line / 2, -line / 2, -line / 2), corner, corner);
        if (iconSize > 0) {
            const auto icon = QImage(QString::fromStdString(":/icons/" + notice.icon + ".png")).scaled(iconSize, iconSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            // The one of a problem has its own colors.
            const auto image = notice.problem ? icon : tinted(icon, QColor(245, 245, 245));
            // Level with the first line.
            const int lineHeight = int(document.firstBlock().layout()->lineAt(0).height());
            painter.drawImage(side, above + (inside - textHeight + lineHeight - iconSize) / 2, image);
        }
        painter.translate(side + iconSize + gap, above + (inside - textHeight) / 2);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text, QColor(245, 245, 245));
        document.documentLayout()->draw(&painter, context);
        for (auto block = document.begin(); block.isValid(); block = block.next()) {
            if (block.text() != LINE) continue;
            const auto middle = std::round(document.documentLayout()->blockBoundingRect(block).center().y());
            painter.fillRect(QRectF(0, middle, textWidth, line), QColor(255, 255, 255, 46));
        }
    }
    return picture;
}

int Overlay::draw(Graphics& graphics, const Notice& notice, Place place, int width, int height, float opacity, int past, int left) {
    if (notice.text.empty() || width <= 0 || height <= 0) return past;
    // From a 720-line screen to a 4K one.
    const int fontSize = std::clamp(height / lines, 12, 48);
    const bool everywhere = place == Place::Everywhere;
    if (!picture || notice != shown || (fontSize != shownSize && !everywhere)) {
        QImage image;
        if (everywhere) {
            image = QImage(1, 1, QImage::Format_RGBA8888_Premultiplied);
            image.fill(QColor(0, 0, 0, std::clamp(int(std::atof(notice.text.c_str()) * 255), 0, 255)));
        } else {
            image = drawn(notice, fontSize);
        }
        const auto w = unsigned(image.width()), h = unsigned(image.height());
        if (!picture || picture->width != w || picture->height != h) picture = graphics.createPicture(w, h, libretrodroid::PixelFormat::RGBA8, false);
        picture->upload(image.constBits(), size_t(image.bytesPerLine()));
        shown = notice;
        shownSize = fontSize;
    }
    const int w = everywhere ? width : int(picture->width), h = everywhere ? height : int(picture->height);
    const int edge = fontSize / 2;
    const int x = everywhere ? 0 : place == Place::Center || place == Place::Bottom ? (width - w) / 2 : place == Place::TopRight ? width - w - edge : place == Place::BottomLeft ? left + edge : edge;
    const int y = everywhere ? 0 : place == Place::Center ? (height - h) / 2 : place == Place::BottomLeft || place == Place::Bottom ? edge + past : height - h - edge - past;
    graphics.drawOver(*picture, {x, y, unsigned(w), unsigned(h)}, opacity);
    return past + h + edge / 2;
}

} // namespace app
