// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <SDL3/SDL.h>

#include <QAbstractNativeEventFilter>
#include <QObject>

#include <vector>

namespace app {

/** Tells several keyboards apart, for each to be a player's. Only on Windows: Qt gives the keys of all of them as one's. */
class Keyboards : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    struct Keyboard {
        /** The same each time it's plugged in the same place. */
        QString id;
        QString name;
    };

    explicit Keyboards(QObject* parent);
    ~Keyboards() override;

    /** Those a key was pressed on: a mouse or a laptop's own buttons may say they are one too. */
    const std::vector<Keyboard>& used() const { return known; }

    bool nativeEventFilter(const QByteArray& type, void* message, qintptr* result) override;

signals:
    /** While the app is in front. [id]: empty when it isn't known. */
    void key(const QString& id, SDL_Scancode place, bool down);

private:
    QString idOf(void* device);

    std::vector<Keyboard> known;
    /** By Windows' number for them, while they're plugged in. */
    std::vector<std::pair<void*, QString>> devices;
};

} // namespace app
