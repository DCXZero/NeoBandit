// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QObject>
#include <QString>

class QNetworkAccessManager;

namespace app {

constexpr const char* APP_VERSION = "1.2.0";

/** Asks GitHub for a newer version for this system. Nothing is downloaded. */
class Updates : public QObject {
    Q_OBJECT

public:
    explicit Updates(QObject* parent = nullptr);
    void check();

    /** "1.10" is newer than "1.9.2". */
    static bool isNewer(const QString& candidate, const QString& current);

signals:
    /** [version]: empty when there's none newer. */
    void checked(const QString& version, const QString& page);
    void failed(const QString& problem);

private:
    QNetworkAccessManager* network;
    bool checking = false;
};

} // namespace app
