// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "updates.h"
#include "translate.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QVersionNumber>

#include <utility>

namespace app {

namespace {

#ifdef _WIN32
constexpr const char* SYSTEM = "windows";
#else
constexpr const char* SYSTEM = "linux";
#endif

} // namespace

Updates::Updates(QObject* parent) : QObject(parent), network(new QNetworkAccessManager(this)) {}

bool Updates::isNewer(const QString& candidate, const QString& current) {
    return QVersionNumber::fromString(candidate).normalized() > QVersionNumber::fromString(current).normalized();
}

void Updates::check() {
    if (std::exchange(checking, true)) return;
    // Not only the latest: that one may be for Android alone.
    QNetworkRequest query(QUrl("https://api.github.com/repos/DCXZero/NeoBandit/releases?per_page=30"));
    query.setRawHeader("Accept", "application/vnd.github+json");
    query.setHeader(QNetworkRequest::UserAgentHeader, "NeoBandit");
    query.setTransferTimeout(20000);
    auto* reply = network->get(query);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        checking = false;
        const auto releases = QJsonDocument::fromJson(reply->readAll());
        if (reply->error() != QNetworkReply::NoError || !releases.isArray()) {
            emit failed(reply->error() != QNetworkReply::NoError ? reply->errorString() : tl("GitHub's answer wasn't understood."));
            return;
        }
        QString best = APP_VERSION, page;
        for (const auto& value : releases.array()) {
            const auto release = value.toObject();
            if (release["draft"].toBool() || release["prerelease"].toBool()) continue;
            bool ours = false;
            for (const auto& file : release["assets"].toArray()) ours |= file.toObject()["name"].toString().contains(SYSTEM, Qt::CaseInsensitive);
            auto version = release["tag_name"].toString();
            if (version.startsWith('v', Qt::CaseInsensitive)) version.remove(0, 1);
            if (!ours || !isNewer(version, best)) continue;
            best = version;
            page = release["html_url"].toString();
        }
        emit checked(page.isEmpty() ? QString() : best, page);
    });
}

} // namespace app
