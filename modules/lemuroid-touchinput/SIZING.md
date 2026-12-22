# Lemuroid-S touch controls: sizing rules

The design rules themselves are in the Notion page "Touch controls design rules"; this file holds
the numbers and how the code applies them: shared C++, `native/shared/src/touch` (`layout.cpp` places
the controls, `engine.cpp` follows the fingers, `skin.cpp` decides what is drawn). `TouchControlsView`
only passes touches on and draws the shapes.

Sizes are the visible button, in millimetres (1 dp ≈ 0.159 mm), at the default Size setting.
The Size slider scales dial and bottom-row sizes by 0.75×–1.5× (default 1.125×), never below the
minimums.

## Size order, targets and minimums

D-pad and face circles > sticks and secondary pads > shoulders and triggers > system and function
buttons.

| Control | Target (phones) | Minimum | Ceiling (tablets) | Notes |
|---|---|---|---|---|
| D-pad / face-button circle | 25–30 mm | 22 mm (148 dp dial) | 35 mm | Both sides share one size. |
| Face button / d-pad arrow | 10–12 mm | 9 mm | 14.5 mm | ≈ 0.41 of the circle (4 buttons). |
| Analog stick base | 17–20 mm | 15 mm | 24 mm | Twice a shoulder button's slot. |
| Shoulder / trigger | 8.5–9.5 mm | 7 mm | 11.5 mm | ≈ 0.35 of the dial. |
| System (Start, Select, Coin, Atari switches) | function size | 6.5 mm | 8 mm | radialScale = function button / shoulder, 0.75–1. |
| Bottom row (fast-forward, turbo, menu, mic, screens) | 8 mm (60 dp at default size) | 6.5 mm (49 dp) | 8 mm | Same size in every system and orientation. |

The shoulder, stick and face-button minimums follow from the circle's (they're fixed ratios of
the dial). Android's minimum touch target is 48 dp (≈ 7.6 mm) including padding.

## Alignment

Each side reports how far its layout reaches below its dial's
center. The side reaching less far is raised so the centers line up exactly, unless the difference
is at least a quarter dial (`ALIGN_TOLERANCE`): then that side's dial is let down into its free
space by up to a third of a dial (`MAX_DIAL_DROP`). Today that's 3DS and PSP (face buttons a third
of a circle lower); every other layout lines up exactly.

## Screen rules

- **Buttons don't keep one physical size on every screen.** They follow the dp sizes above, and
  give way to the game on small screens, down to the minimums. Past the minimums they take the room
  they need (each side's floor).
- **Portrait:** the controls take at most 55% of the screen's height, unless the minimums need
  more. Only short phones (16:9, 360×640 dp) hit this, with stick layouts.
- **Portrait sizing:** each side gets half the width; the dial grows up to 200 dp × Size.
- **Landscape, game under the controls (most systems), phones** (screen under 480 dp tall, or
  120 dp beside a 4:3 picture): each side keeps to the room beside the game picture plus 16 dp
  (about a quarter of a button). The picture's shape is the core's real one, live
  (`TouchControlsConfig.aspectRatio`: GBA 3:2, a widescreen option's 16:9), so wider pictures shrink
  the controls, down to their minimums; then they cover the game. The dial grows up to 160 dp × Size.
- **Landscape, game beside the controls (DS, 3DS):** DS sides take at most 20% of the width each,
  but never under 170 dp (nor under the minimums). The picture reaches 48 dp under each side's
  inner edge, so the wide DS/3DS pictures are bigger.
- **Select and Start (and Coin) in landscape:** they move to the outer side of the top of each
  circle, away from the picture: next to L and R in layouts with shoulder buttons (GBA, SNES, DS,
  3DS, PSP), in the outer top corner in layouts without them (NES, GB, GG, SMS, PCE, Genesis 3
  buttons, Atari 7800, Lynx, NGP, arcade 4 buttons). In portrait they stay on the inner side.
- **Tablets:** no room beside the picture; the dial caps (200/160 dp × Size) keep the controls
  from growing with the screen; they stay in the bottom corners.
- **Bottom row:** a row that can't fit its side's width (DS: three buttons) shrinks to fit, never
  under its minimum (the side widens instead), and both sides use the same size. In stick layouts
  the row goes up beside the stick.

## Audit (default Size, visible mm)

| Screen | Circle | Face | Shoulder | Stick | Bottom row | Game height (portrait) |
|---|---|---|---|---|---|---|
| Small phone 360×640, portrait | 22–26 | 9.2–10.7 | 7.0–8.2 | 15–17.6 | 7.0–8.0 | 46–58% |
| Small phone, landscape | 22–24 | 9.1–10.0 | 6.9–7.6 | 15–16.5 | 6.5–8.2 | – |
| Compact phone 360×780, portrait | 25–26 | 10.5–10.7 | 8.0–8.2 | 17.4–17.7 | 7.0–8.0 | 51–65% |
| Compact phone, landscape | 22–24 | 9.3–10.0 | 7.0–7.6 | 15–16.5 | 6.5–8.2 | – |
| Typical phone 411×891, portrait | 29–30 | 12.2–12.4 | 9.4–9.7 | 20–20.6 | 8.2 | 51–66% |
| Typical phone, landscape | 25.5–27 | 10.5–11.3 | 8.1–8.7 | 17.4–18.6 | 6.9–8.2 | – |
| Typical phone, landscape, 3:2 (GBA) or 16:9 picture | 22–27 | 9.1–11.3 | 6.9–8.7 | 15–18.6 | 6.7–8.2 | – |
| Typical phone, Size at its smallest | 22 | 9.1–9.3 | 6.9–7.0 | 15–15.4 | 6.5 | 62–73% |
| 7" tablet 600×960, portrait | 34 | 14.3 | 11.2 | 23.7 | 8.2 | 48–66% |
| 10" tablet 800×1280, both | 27–34 | 11.3–14.3 | 8.7–11.2 | 18.7–23.7 | 8.2 | 61–74% |

Ranges span the systems; the low ends are the stick layouts (smaller dials) and DS (three-button
row). The 3:2 / 16:9 high ends are 3DS (game beside the controls). The tests in
`native/shared/tests/touch_controls_test.cpp` lay out every controller on every screen above and fail
when something overlaps or gets under its minimum.
