/*
 *     Copyright (C) 2019  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "input.h"

#include <algorithm>
#include <cmath>

#include "libretro.h"

namespace libretrodroid {

static int16_t pointerCoordinate(float screenPosition) {
    double value = 2.0 * (screenPosition - 0.5f) * Input::MAX_RANGE_MOTION;
    return (int16_t) std::clamp(value, (double) -Input::MAX_RANGE_MOTION, (double) Input::MAX_RANGE_MOTION);
}

int16_t Input::getInputState(unsigned port, unsigned device, unsigned index, unsigned id) {
    if (port >= MAX_PORTS) return 0;
    std::lock_guard<std::mutex> guard(lock);
    if (melonDsButtons && device == RETRO_DEVICE_JOYPAD) {
        const auto pressed = [&](unsigned button) { return stateOf(port, device, index, button) != 0; };
        constexpr unsigned MICROPHONE = RETRO_DEVICE_ID_JOYPAD_L2, CLOSE = RETRO_DEVICE_ID_JOYPAD_L3;
        if (id == RETRO_DEVICE_ID_JOYPAD_L3) return pressed(MICROPHONE);
        if (id == RETRO_DEVICE_ID_JOYPAD_L2) return pressed(CLOSE);
        if (id == RETRO_DEVICE_ID_JOYPAD_Y) return pressed(id) || pressed(CLOSE);
    }
    return stateOf(port, device, index, id);
}

int16_t Input::stateOf(unsigned port, unsigned device, unsigned index, unsigned id) {
    if (port == 0) {
        // The touch controls come first; a gamepad on the same port does what they leave free.
        if (device == RETRO_DEVICE_JOYPAD && id < 16 && (touch.visible & (1u << id)) != 0) return 1;
        if (device == RETRO_DEVICE_ANALOG && id <= RETRO_DEVICE_ID_ANALOG_Y) {
            const bool left = index == RETRO_DEVICE_INDEX_ANALOG_LEFT, right = index == RETRO_DEVICE_INDEX_ANALOG_RIGHT;
            const uint32_t bit = left ? TouchState::LEFT_STICK : right ? TouchState::RIGHT_STICK : 0;
            if ((touch.visible & bit) != 0) {
                const Stick& stick = left ? touch.visibleLeft : touch.visibleRight;
                return (int16_t) ((id == RETRO_DEVICE_ID_ANALOG_X ? stick.x : stick.y) * MAX_RANGE_MOTION);
            }
        }
        if (device == RETRO_DEVICE_POINTER && index == 0) {
            const bool pressed = (touch.visible & TouchState::POINTER) != 0;
            switch (id) {
                case RETRO_DEVICE_ID_POINTER_PRESSED: return pressed ? 1 : 0;
                // Let go: far away, never a spot on screen.
                case RETRO_DEVICE_ID_POINTER_X: return pointerCoordinate(pressed ? touch.visiblePointer.x : -10);
                case RETRO_DEVICE_ID_POINTER_Y: return pointerCoordinate(pressed ? touch.visiblePointer.y : -10);
                default: return 0;
            }
        }
    }

    switch (device) {
        case RETRO_DEVICE_JOYPAD: {
            switch (id) {
                case RETRO_DEVICE_ID_JOYPAD_LEFT: {
                    bool axis = pads[port].dpadXAxis == -1;
                    bool buttons = anyPressed(
                        port,
                        RETRO_DEVICE_ID_JOYPAD_LEFT,
                        Input::RETRO_DEVICE_ID_JOYPAD_DOWN_LEFT,
                        Input::RETRO_DEVICE_ID_JOYPAD_UP_LEFT
                    );
                    return axis || buttons;
                }
                case RETRO_DEVICE_ID_JOYPAD_RIGHT: {
                    bool axis = pads[port].dpadXAxis == 1;
                    bool buttons = anyPressed(
                        port,
                        RETRO_DEVICE_ID_JOYPAD_RIGHT,
                        Input::RETRO_DEVICE_ID_JOYPAD_UP_RIGHT,
                        Input::RETRO_DEVICE_ID_JOYPAD_DOWN_RIGHT
                    );
                    return axis || buttons;
                }
                case RETRO_DEVICE_ID_JOYPAD_UP: {
                    bool axis = pads[port].dpadYAxis == -1;
                    bool buttons = anyPressed(
                        port,
                        RETRO_DEVICE_ID_JOYPAD_UP,
                        Input::RETRO_DEVICE_ID_JOYPAD_UP_LEFT,
                        Input::RETRO_DEVICE_ID_JOYPAD_UP_RIGHT
                    );
                    return axis || buttons;
                }
                case RETRO_DEVICE_ID_JOYPAD_DOWN: {
                    bool axis = pads[port].dpadYAxis == 1;
                    bool buttons = anyPressed(
                        port,
                        RETRO_DEVICE_ID_JOYPAD_DOWN,
                        Input::RETRO_DEVICE_ID_JOYPAD_DOWN_LEFT,
                        Input::RETRO_DEVICE_ID_JOYPAD_DOWN_RIGHT
                    );
                    return axis || buttons;
                }
                default:
                    return anyPressed(port, id);
            }
        }

        case RETRO_DEVICE_ANALOG: {
            switch (index) {
                case RETRO_DEVICE_INDEX_ANALOG_LEFT:
                    switch (id) {
                        case RETRO_DEVICE_ID_ANALOG_X:
                            return (int16_t) (pads[port].joypadLeftXAxis * MAX_RANGE_MOTION);
                        case RETRO_DEVICE_ID_ANALOG_Y:
                            return (int16_t) (pads[port].joypadLeftYAxis * MAX_RANGE_MOTION);
                        default:
                            return 0;
                    }
                case RETRO_DEVICE_INDEX_ANALOG_RIGHT:
                    switch (id) {
                        case RETRO_DEVICE_ID_ANALOG_X:
                            return (int16_t) (pads[port].joypadRightXAxis * MAX_RANGE_MOTION);
                        case RETRO_DEVICE_ID_ANALOG_Y:
                            return (int16_t) (pads[port].joypadRightYAxis * MAX_RANGE_MOTION);
                        default:
                            return 0;
                    }
                default:
                    return 0;
            }
        }

        case RETRO_DEVICE_POINTER: {
            // TODO... Here we should hanlde multitouch...
            if (index > 0) {
                return 0;
            }

            switch (id) {
                case RETRO_DEVICE_ID_POINTER_PRESSED: {
                    bool isXActive = pads[port].pointerScreenXAxis >= 0;
                    bool isYActive = pads[port].pointerScreenYAxis >= 0;
                    return (int16_t) (isXActive && isYActive ? 1 : 0);
                }

                // NeoBandit: kept in range: a released pointer (far off screen) overflowed int16
                // and could read as a touch somewhere on screen.
                case RETRO_DEVICE_ID_POINTER_X:
                    return pointerCoordinate(pads[port].pointerScreenXAxis);

                case RETRO_DEVICE_ID_POINTER_Y:
                    return pointerCoordinate(pads[port].pointerScreenYAxis);

                default:
                    return 0;
            }
        }

        default:
            return 0;
    }
}

void Input::reset() {
    std::lock_guard<std::mutex> guard(lock);
    for (auto& pad : pads) pad = GamePadState {};
    // Taps from before a pause are over.
    touch.pending = touch.current = touch.previous = touch.gap = 0;
    showTouch();
}

void Input::clear() {
    std::lock_guard<std::mutex> guard(lock);
    for (auto& pad : pads) pad = GamePadState {};
    touch = TouchState {};
}

void Input::setTouchHeld(uint32_t held, uint32_t of) {
    touch.pending |= held & ~touch.live;
    touch.live = (touch.live & ~of) | held;
}

void Input::setTouchPad(uint32_t buttons, float leftX, float leftY, float rightX, float rightY) {
    std::lock_guard<std::mutex> guard(lock);
    const Stick left = {std::clamp(leftX, -1.0f, 1.0f), std::clamp(leftY, -1.0f, 1.0f)};
    const Stick right = {std::clamp(rightX, -1.0f, 1.0f), std::clamp(rightY, -1.0f, 1.0f)};
    uint32_t held = buttons & 0xFFFF;
    if (left.pushed()) {
        held |= TouchState::LEFT_STICK;
        touch.left = left;
    }
    if (right.pushed()) {
        held |= TouchState::RIGHT_STICK;
        touch.right = right;
    }
    setTouchHeld(held, 0xFFFF | TouchState::LEFT_STICK | TouchState::RIGHT_STICK);
}

void Input::showTouch() {
    uint32_t tapped = touch.current | touch.previous;
    // A thumb that rolled to another direction is there now: the old one would make a diagonal, or
    // left and right at once.
    constexpr uint32_t DIRECTIONS = 1u << RETRO_DEVICE_ID_JOYPAD_UP | 1u << RETRO_DEVICE_ID_JOYPAD_DOWN |
                                    1u << RETRO_DEVICE_ID_JOYPAD_LEFT | 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if ((touch.live & DIRECTIONS) != 0) {
        tapped &= ~DIRECTIONS;
    } else if ((touch.current & DIRECTIONS) != 0) {
        tapped &= ~(DIRECTIONS & ~touch.current);
    }
    touch.visible = (touch.live | tapped) & ~touch.gap;
    touch.visibleLeft = touch.left;
    touch.visibleRight = touch.right;
    touch.visiblePointer = touch.pointer;
}

void Input::startRun() {
    std::lock_guard<std::mutex> guard(lock);
    touch.previous = touch.current;
    touch.gap = touch.pending & touch.visible & TOUCH_TAPS;
    touch.current = touch.pending & ~touch.gap;
    touch.pending = touch.gap;
    showTouch();
}

void Input::poll() {
    std::lock_guard<std::mutex> guard(lock);
    // What this run has shown already waits for the next one: it was let go in between.
    const uint32_t waits = touch.pending & (touch.visible | touch.gap) & TOUCH_TAPS;
    touch.current |= touch.pending & ~waits;
    touch.pending = waits;
    showTouch();
}

void Input::onButton(unsigned int port, int retroId, bool pressed) {
    if (port >= MAX_PORTS || retroId < 0) {
        return;
    }
    std::lock_guard<std::mutex> guard(lock);
    if (pressed) {
        pads[port].pressedKeys.insert(retroId);
    } else {
        pads[port].pressedKeys.erase(retroId);
    }
}

void Input::onMotionEvent(int port, int motionSource, float xAxis, float yAxis) {
    if (port < 0 || port >= MAX_PORTS) {
        return;
    }
    std::lock_guard<std::mutex> guard(lock);
    switch (motionSource) {
        case Input::MOTION_SOURCE_DPAD:
            pads[port].dpadXAxis = (int) round(xAxis);
            pads[port].dpadYAxis = (int) round(yAxis);
            break;

        case Input::MOTION_SOURCE_ANALOG_LEFT:
            pads[port].joypadLeftXAxis = xAxis;
            pads[port].joypadLeftYAxis = yAxis;
            break;

        case Input::MOTION_SOURCE_ANALOG_RIGHT:
            pads[port].joypadRightXAxis = xAxis;
            pads[port].joypadRightYAxis = yAxis;
            break;

        case Input::MOTION_SOURCE_POINTER:
            if (port == 0) {
                const bool pressed = xAxis >= 0 && yAxis >= 0;
                if (pressed) touch.pointer = {xAxis, yAxis};
                setTouchHeld(pressed ? TouchState::POINTER : 0, TouchState::POINTER);
            }
            pads[port].pointerScreenXAxis = xAxis;
            pads[port].pointerScreenYAxis = yAxis;
            break;
    }
}

template<typename... T>
bool Input::anyPressed(unsigned int port, unsigned int id, T &... args) const {
    return anyPressed(port, id) || anyPressed(port, args...);
}

bool Input::anyPressed(unsigned int port, unsigned int id) const {
    return pads[port].pressedKeys.count(id) > 0;
}

} //namespace libretrodroid
