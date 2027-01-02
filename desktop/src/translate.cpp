// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "translate.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <QTranslator>

#include <algorithm>
#include <iterator>

#include "texts.h"

namespace app {

namespace {

/** In the order of the font's own: its private letters start at U+E000. */
constexpr char16_t SYMBOLS[] = {u'\u2715', u'\u25CB', u'\u25A1', u'\u25B3'};
constexpr char16_t FIRST_SYMBOL = 0xE000;

QString inUse = "en";
/** By the English ones, without the "&" of menus. */
QHash<QString, QString> all;

QString plain(const QString& english) {
    auto text = english;
    if (text.contains('&') && !text.contains("&&") && !text.contains("&nbsp;") && !text.contains("&gt;")) text.remove('&');
    return text;
}

/** Null if there's none. */
QString found(const QString& english) {
    if (all.isEmpty()) return {};
    const auto key = plain(english);
    auto text = all.value(key);
    // What opens a window is called as what it's for.
    if (text.isNull() && key.endsWith("...")) if (text = all.value(key.chopped(3)); !text.isNull()) text += "...";
    // The letter for Alt: the first, where people type with letters. Two with the same one take turns.
    if (!text.isEmpty() && key.size() < english.size() && text[0].isLetter() && text[0].unicode() < 0x500) text.prepend('&');
    return text;
}

/** Qt's own texts, such as the buttons of its messages. */
class QtTexts : public QTranslator {
public:
    using QTranslator::QTranslator;
    bool isEmpty() const override { return false; }
    QString translate(const char*, const char* source, const char*, int) const override {
        return found(QString::fromUtf8(source));
    }
};

/** What the system's languages, the preferred first, have here. */
QString systemLanguage() {
    for (const auto& name : QLocale::system().uiLanguages()) {
        const QLocale wanted(name);
        if (wanted.language() == QLocale::English) return "en";
        QString near;
        for (const auto& [id, title] : languages()) {
            const QLocale one(id);
            if (one.language() != wanted.language() && !(one.language() == QLocale::NorwegianBokmal && wanted.language() == QLocale::NorwegianNynorsk)) continue;
            if (one.script() == wanted.script() && one.territory() == wanted.territory()) return id;
            if (near.isEmpty() || (one.script() == wanted.script() && QLocale(near).script() != wanted.script())) near = id;
        }
        if (!near.isEmpty()) return near;
    }
    return "en";
}

} // namespace

const std::vector<std::pair<QString, QString>>& languages() {
    static const std::vector<std::pair<QString, QString>> list = {
        {"en", "English"}, {"af", "Afrikaans"}, {"ca", "Català"}, {"cs", "Čeština"}, {"da", "Dansk"}, {"de", "Deutsch"}, {"es", "Español"}, {"fr", "Français"},
        {"it", "Italiano"}, {"hu", "Magyar"}, {"nl", "Nederlands"}, {"nb", "Norsk bokmål"}, {"pl", "Polski"}, {"pt-BR", "Português (Brasil)"}, {"pt-PT", "Português (Portugal)"},
        {"ro", "Română"}, {"fi", "Suomi"}, {"sv", "Svenska"}, {"vi", "Tiếng Việt"}, {"tr", "Türkçe"}, {"el", "Ελληνικά"}, {"ru", "Русский"}, {"sr", "Српски"}, {"uk", "Українська"},
        {"he", "עברית"}, {"ar", "العربية"}, {"ja", "日本語"}, {"ko", "한국어"}, {"zh-CN", "简体中文"}, {"zh-TW", "繁體中文"},
    };
    return list;
}

const QString& languageInUse() { return inUse; }

void loadLanguage(const QString& language) {
    inUse = language.isEmpty() ? systemLanguage() : language;
    // Dates and numbers go with the texts; the system's own way of writing them, when it's the system's language.
    if (!language.isEmpty()) QLocale::setDefault(QLocale(language));
    if (inUse == "en") return;
    all = translatedTexts();
    QFile file(":/translations/" + inUse + ".tsv");
    if (file.open(QIODevice::ReadOnly)) {
        for (auto line : QString::fromUtf8(file.readAll()).split('\n')) {
            line.replace("\\n", "\n");
            if (const auto tab = line.indexOf('\t'); tab > 0) all.insert(line.left(tab), line.mid(tab + 1));
        }
    }
    QCoreApplication::installTranslator(new QtTexts(qApp));
}

QString tl(const QString& english) {
    const auto text = found(english);
    return withSymbols(text.isNull() ? english : text);
}

QString withSymbols(QString text) {
    for (char16_t i = 0; i < std::size(SYMBOLS); i++) text.replace(QChar(SYMBOLS[i]), QChar(char16_t(FIRST_SYMBOL + i)));
    return text;
}

bool isSymbol(QChar letter) {
    return std::ranges::find(SYMBOLS, letter.unicode()) != std::end(SYMBOLS) || (letter.unicode() >= FIRST_SYMBOL && letter.unicode() < FIRST_SYMBOL + std::size(SYMBOLS));
}

QString tl(const char* english) { return tl(QString::fromUtf8(english)); }
std::string tls(const char* english) { return tl(english).toStdString(); }

} // namespace app
