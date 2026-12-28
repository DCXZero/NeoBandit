// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: checks of the touch controls' input: quick taps count, nothing stays pressed, and a
// gamepad on the same port keeps working.

#include <cstdio>

#include "input.h"
#include "libretro.h"

using libretrodroid::Input;

namespace {

int failures = 0;

void check(bool ok, const char* what, int line) {
    if (ok) return;
    std::printf("line %d: %s\n", line, what);
    failures++;
}
#define CHECK(condition) check(condition, #condition, __LINE__)

constexpr unsigned A = RETRO_DEVICE_ID_JOYPAD_A, B = RETRO_DEVICE_ID_JOYPAD_B;
constexpr unsigned LEFT = RETRO_DEVICE_ID_JOYPAD_LEFT, RIGHT = RETRO_DEVICE_ID_JOYPAD_RIGHT;

int pressed(Input& input, unsigned id, unsigned port = 0) {
    return input.getInputState(port, RETRO_DEVICE_JOYPAD, 0, id);
}
int axis(Input& input, unsigned stick, unsigned id) { return input.getInputState(0, RETRO_DEVICE_ANALOG, stick, id); }
int pointer(Input& input, unsigned id) { return input.getInputState(0, RETRO_DEVICE_POINTER, 0, id); }
void touch(Input& input, uint32_t buttons) { input.setTouchPad(buttons, 0, 0, 0, 0); }
void run(Input& input) {
    input.startRun();
    input.poll();
}

} // namespace

int main() {
    {
        Input input; // melonDS DS: L2 is the microphone (its L3), L3 closes the console (its L2 + Y).
        constexpr unsigned L2 = RETRO_DEVICE_ID_JOYPAD_L2, L3 = RETRO_DEVICE_ID_JOYPAD_L3, Y = RETRO_DEVICE_ID_JOYPAD_Y;
        input.setMelonDsButtons(true);
        touch(input, 1 << L2 | 1 << Y);
        run(input);
        CHECK(pressed(input, L3) && pressed(input, Y) && !pressed(input, L2));
        input.clear();
        input.onButton(0, L3, true);
        CHECK(pressed(input, L2) && pressed(input, Y) && !pressed(input, L3));
        input.onButton(0, L3, false);
        CHECK(!pressed(input, L2) && !pressed(input, Y));
        input.setMelonDsButtons(false);
        input.onButton(0, L3, true);
        CHECK(pressed(input, L3) && !pressed(input, L2) && !pressed(input, Y));
    }
    {
        Input input; // A tap between two frames: visible for two, then gone.
        touch(input, 1 << A);
        touch(input, 0);
        run(input);
        CHECK(pressed(input, A));
        CHECK(!pressed(input, A, 1));
        run(input);
        CHECK(pressed(input, A));
        run(input);
        CHECK(!pressed(input, A));
    }
    {
        Input input; // Held for long: let go at once.
        touch(input, 1 << A);
        for (int i = 0; i < 10; i++) {
            run(input);
            CHECK(pressed(input, A));
        }
        touch(input, 0);
        run(input);
        CHECK(!pressed(input, A));
    }
    {
        Input input; // Pressed while a frame runs, before the core asks: this frame has it already.
        input.startRun();
        touch(input, 1 << B);
        CHECK(!pressed(input, B));
        input.poll();
        CHECK(pressed(input, B));
        touch(input, 0);
        CHECK(pressed(input, B)); // The same answer for the whole frame.
        run(input);
        CHECK(pressed(input, B));
        run(input);
        CHECK(!pressed(input, B));
    }
    {
        Input input; // A thumb rolling over the d-pad never presses left and right together.
        touch(input, 1 << LEFT);
        run(input);
        touch(input, 1 << RIGHT);
        run(input);
        CHECK(pressed(input, RIGHT));
        CHECK(!pressed(input, LEFT));
        touch(input, 0);
        run(input);
        CHECK(pressed(input, RIGHT));
        CHECK(!pressed(input, LEFT));
        run(input);
        CHECK(!pressed(input, RIGHT));
    }
    {
        Input input; // Two quick taps are two presses, even when the core never saw the release.
        touch(input, 1 << LEFT);
        run(input);
        CHECK(pressed(input, LEFT));
        touch(input, 0);
        touch(input, 1 << LEFT);
        run(input);
        CHECK(!pressed(input, LEFT));
        run(input);
        CHECK(pressed(input, LEFT));
        run(input);
        CHECK(pressed(input, LEFT)); // Still held.
        // The same while a frame runs, and let go before the next one.
        input.startRun();
        touch(input, 0);
        touch(input, 1 << LEFT);
        touch(input, 0);
        input.poll();
        CHECK(!pressed(input, LEFT)); // This one shows the release already.
        run(input);
        CHECK(pressed(input, LEFT));
        run(input);
        CHECK(pressed(input, LEFT));
        run(input);
        CHECK(!pressed(input, LEFT));
    }
    {
        Input input; // Pausing lets go of the gamepad; what the touch controls still hold stays.
        touch(input, 1 << A);
        input.onButton(0, B, true);
        run(input);
        input.reset();
        run(input);
        CHECK(pressed(input, A) && !pressed(input, B));
        input.clear();
        CHECK(!pressed(input, A));
    }
    {
        Input input; // A quick push of a stick (N64's C-buttons).
        input.setTouchPad(0, 0, 0, 0, -1);
        input.setTouchPad(0, 0, 0, 0, 0);
        run(input);
        CHECK(axis(input, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y) == -Input::MAX_RANGE_MOTION);
        CHECK(axis(input, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y) == 0);
        run(input);
        run(input);
        CHECK(axis(input, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y) == 0);
    }
    {
        Input input; // A gamepad on the same port works along with the touch controls.
        input.onButton(0, B, true);
        input.onMotionEvent(0, Input::MOTION_SOURCE_ANALOG_LEFT, 1, 0);
        touch(input, 1 << A);
        run(input);
        CHECK(pressed(input, A) && pressed(input, B));
        CHECK(axis(input, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == Input::MAX_RANGE_MOTION);
        touch(input, 0);
        run(input);
        run(input);
        CHECK(!pressed(input, A) && pressed(input, B));
        input.reset();
        CHECK(!pressed(input, B));
    }
    {
        Input input; // A quick tap on the DS's screen, and where it was.
        input.onMotionEvent(0, Input::MOTION_SOURCE_POINTER, 0.75f, 0.5f);
        input.onMotionEvent(0, Input::MOTION_SOURCE_POINTER, -10, -10);
        run(input);
        CHECK(pointer(input, RETRO_DEVICE_ID_POINTER_PRESSED));
        CHECK(pointer(input, RETRO_DEVICE_ID_POINTER_X) == Input::MAX_RANGE_MOTION / 2);
        CHECK(pointer(input, RETRO_DEVICE_ID_POINTER_Y) == 0);
        run(input);
        run(input);
        CHECK(!pointer(input, RETRO_DEVICE_ID_POINTER_PRESSED));
        // Outside the picture: no touch.
        input.onMotionEvent(0, Input::MOTION_SOURCE_POINTER, -0.1f, 0.5f);
        run(input);
        CHECK(!pointer(input, RETRO_DEVICE_ID_POINTER_PRESSED));
    }
    if (failures == 0) std::printf("input: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
