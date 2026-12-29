// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "droplabel.h"

#ifdef _WIN32

#include <QCoreApplication>
#include <QWindowsMimeConverter>

#include <windows.h>
#include <shlobj.h>

namespace app {

namespace {

/** Asking whether this is there is how Qt shows what's being dragged: the text is written in it. */
const QString ASKED = "application/x-neobandit-drop-label";

void write(IDataObject& dragged, const DROPDESCRIPTION& label) {
    static const auto format = CLIPFORMAT(RegisterClipboardFormatW(L"DropDescription"));
    FORMATETC place {format, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM medium {};
    medium.tymed = TYMED_HGLOBAL;
    medium.hGlobal = GlobalAlloc(GHND, sizeof label);
    if (medium.hGlobal == nullptr) return;
    *static_cast<DROPDESCRIPTION*>(GlobalLock(medium.hGlobal)) = label;
    GlobalUnlock(medium.hGlobal);
    // Taken: it frees it.
    if (FAILED(dragged.SetData(&place, &medium, TRUE))) GlobalFree(medium.hGlobal);
}

class Label : public QWindowsMimeConverter {
public:
    QString action;
    IDataObject* dragged = nullptr;

    bool canConvertToMime(const QString& type, IDataObject* object) const override {
        if (type != ASKED) return false;
        const_cast<Label*>(this)->show(object);
        return false;
    }
    bool canConvertFromMime(const FORMATETC&, const QMimeData*) const override { return false; }
    bool convertFromMime(const FORMATETC&, const QMimeData*, STGMEDIUM*) const override { return false; }
    QList<FORMATETC> formatsForMime(const QString&, const QMimeData*) const override { return {}; }
    QVariant convertToMime(const QString&, IDataObject*, QMetaType) const override { return {}; }
    QString mimeForFormat(const FORMATETC&) const override { return {}; }

    void clear() {
        if (dragged == nullptr) return;
        DROPDESCRIPTION none {};
        none.type = DROPIMAGE_INVALID;
        write(*dragged, none);
        dragged->Release();
        dragged = nullptr;
    }

private:
    void show(IDataObject* object) {
        clear();
        object->AddRef();
        dragged = object;
        DROPDESCRIPTION label {};
        label.type = DROPIMAGE_COPY;
        action.left(MAX_PATH - 1).toWCharArray(label.szMessage);
        QCoreApplication::applicationName().left(MAX_PATH - 1).toWCharArray(label.szInsert);
        write(*object, label);
    }
};

/** Made with the first drag, when there is an app for it to join, and never destroyed: by then the app would be gone. */
Label& label() {
    static auto* only = new Label;
    return *only;
}

} // namespace

void showDropLabel(const QMimeData& dragged, const QString& action) {
    label().action = action;
    (void)dragged.hasFormat(ASKED);
}

void clearDropLabel() { label().clear(); }

} // namespace app

#else

namespace app {

void showDropLabel(const QMimeData&, const QString&) {}
void clearDropLabel() {}

} // namespace app

#endif
