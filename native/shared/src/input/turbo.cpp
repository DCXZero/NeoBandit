// SPDX-License-Identifier: GPL-3.0-or-later

#include "turbo.h"

#include <cstdlib>

namespace lemuroid::input {

bool isTurboButton(int button) {
    return button == 0 || button == 1 || (button >= 8 && button <= 13);
}

void Turbo::setTurboHeld(int port, bool held) {
    if (held) {
        held_.insert(port);
    } else {
        held_.erase(port);
    }
}

Turbo::Action Turbo::onButton(int port, int button, bool pressed) {
    PortButton key{port, button};
    if (!pressed) {
        if (toggles_.erase(key) > 0) return Action::Consumed;
        return repeating_.erase(key) > 0 ? Action::StopRepeat : Action::Pass;
    }

    if (held_.contains(port) && isTurboButton(button)) {
        auto& buttons = buttons_[port];
        if (!buttons.erase(button)) buttons.insert(button);
        changed_ = true;
        toggles_.insert(key);
        return Action::Consumed;
    }

    auto found = buttons_.find(port);
    if (found == buttons_.end() || !found->second.contains(button)) return Action::Pass;
    repeating_.insert(key);
    return Action::StartRepeat;
}

std::vector<Turbo::PortButton> Turbo::releaseAll() {
    std::vector<PortButton> released(repeating_.begin(), repeating_.end());
    repeating_.clear();
    toggles_.clear();
    held_.clear();
    return released;
}

std::vector<Turbo::PortButton> Turbo::clear(bool forget) {
    std::vector<PortButton> released(repeating_.begin(), repeating_.end());
    repeating_.clear();
    buttons_.clear();
    if (forget) {
        restored_ = true;
        changed_ = true;
    } else {
        // Not remembered as "no turbo": the next restore brings the game's buttons back.
        restored_ = false;
    }
    return released;
}

bool Turbo::beginRestore() {
    if (restored_) return false;
    restored_ = true;
    return true;
}

void Turbo::restore(const std::map<int, std::set<int>>& saved) {
    // Unless a button was toggled meanwhile.
    if (buttons_.empty()) buttons_ = saved;
}

bool Turbo::takeChanged() {
    bool changed = changed_;
    changed_ = false;
    return changed;
}

std::set<int> Turbo::buttons(int port) const {
    auto found = buttons_.find(port);
    return found == buttons_.end() ? std::set<int>{} : found->second;
}

std::string Turbo::encode() const {
    return encode(buttons_);
}

std::string Turbo::encode(const std::map<int, std::set<int>>& buttons) {
    std::string result;
    for (const auto& [port, set] : buttons) {
        if (set.empty()) continue;
        if (!result.empty()) result += ';';
        result += std::to_string(port) + ':';
        bool first = true;
        for (int button : set) {
            if (!first) result += ',';
            result += std::to_string(button);
            first = false;
        }
    }
    return result;
}

namespace {

/** Kotlin's toIntOrNull: an optional sign, then digits only. */
bool parseInt(const std::string& text, int& out) {
    if (text.empty() || text.size() > 11) return false;
    size_t i = text[0] == '-' || text[0] == '+' ? 1 : 0;
    if (i == text.size()) return false;
    for (size_t j = i; j < text.size(); j++) {
        if (text[j] < '0' || text[j] > '9') return false;
    }
    long long value = std::strtoll(text.c_str(), nullptr, 10);
    if (value < -2147483648LL || value > 2147483647LL) return false;
    out = static_cast<int>(value);
    return true;
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) return parts;
        start = end + 1;
    }
}

} // namespace

std::map<int, std::set<int>> Turbo::decode(const std::string& value) {
    std::map<int, std::set<int>> result;
    for (const auto& part : split(value, ';')) {
        size_t colon = part.find(':');
        int port;
        if (!parseInt(part.substr(0, colon), port)) continue;
        std::set<int> buttons;
        if (colon != std::string::npos) {
            for (const auto& code : split(part.substr(colon + 1), ',')) {
                int button;
                if (parseInt(code, button) && isTurboButton(button)) buttons.insert(button);
            }
        }
        result[port] = buttons;
    }
    return result;
}

} // namespace lemuroid::input
