// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "touchdialog.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include "card.h"
#include "settings.h"
#include "texts.h"
#include "translate.h"

namespace app {

namespace touch = lemuroid::touch;

TouchDialog::TouchDialog(Settings& settings, const lemuroid::catalog::ControllerConfig& controller, touch::Orientation orientation, bool fastForwards, QWidget* parent)
        : QDialog(parent), settings(settings), key(QString::fromStdString(touch::preferenceKey(controller.touchControllerId, orientation))),
          now(settings.touchPlace(key)) {
    setWindowTitle(tl(EDIT_TOUCH));
    auto* card = new Card;
    std::vector<std::pair<QSlider*, float touch::Settings::*>> sliders;
    // The opacity in steps of 10%. The others are exact: where the controls go.
    const auto add = [&](const char* name, float touch::Settings::*value, float least = 0, int steps = 100) {
        auto* slider = new QSlider(Qt::Horizontal);
        slider->setRange(qRound(least * float(steps)), steps);
        if (steps <= 10) slider->setPageStep(1);
        slider->setValue(qRound(now.*value * float(steps)));
        connect(slider, &QSlider::valueChanged, this, [this, value, steps](int chosen) {
            now.*value = float(chosen) / float(steps);
            this->settings.setTouchPlace(key, now);
            emit changed();
        });
        card->row(text(name), slider);
        sliders.emplace_back(slider, value);
    };
    add("touch_edit_size", &touch::Settings::scale);
    add("touch_edit_margin_x", &touch::Settings::marginX);
    add("touch_edit_margin_y", &touch::Settings::marginY);
    add("touch_edit_opacity", &touch::Settings::opacity, touch::MIN_OPACITY, 10);
    if (controller.allowTouchRotation) add("touch_edit_rotation", &touch::Settings::rotation);
    const auto check = [&](const char* name, bool on, void (Settings::*set)(bool)) {
        auto* box = new QCheckBox(text(name));
        box->setChecked(on);
        connect(box, &QCheckBox::toggled, this, [this, set](bool chosen) {
            (this->settings.*set)(chosen);
            emit changed();
        });
        card->add(box);
    };
    if (fastForwards) check("settings_title_fast_forward_button", settings.touchFastForward(), &Settings::setTouchFastForward);
    check("settings_title_turbo_button", settings.touchTurbo(), &Settings::setTouchTurbo);

    auto* reset = new QPushButton(tl("Reset"));
    reset->setAutoDefault(false);
    connect(reset, &QPushButton::clicked, this, [this, sliders] {
        now = touch::defaultSettings(0, 0, 0);
        for (const auto& [slider, value] : sliders) {
            const QSignalBlocker quiet(slider);
            slider->setValue(qRound(now.*value * float(slider->maximum())));
        }
        this->settings.setTouchPlace(key, now);
        emit changed();
    });
    auto* done = new QPushButton(tl("Done"));
    done->setDefault(true);
    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(reset);
    buttons->addWidget(done);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(card);
    layout->addLayout(buttons);
}

} // namespace app
