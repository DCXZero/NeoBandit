// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QString>

#include <string>
#include <utility>
#include <vector>

namespace app {

/**
 * The app's texts are written in English where they're used, and found by that: in resources/translations, or
 * among the Android app's own; one that ends in "...", also without that. One that's nowhere stays in English. translations.py lists what's missing.
 */
QString tl(const char* english);
QString tl(const QString& english);
std::string tls(const char* english);
/** A text that is translated later, where it's used. */
constexpr const char* later(const char* english) { return english; }

/** Before any text is asked for. [language]: one of languages(); empty: the system's. */
void loadLanguage(const QString& language);
/** What the texts are in: "en", "pt-BR"... */
const QString& languageInUse();
/** The ones there are, each in its own words. */
const std::vector<std::pair<QString, QString>>& languages();

} // namespace app
