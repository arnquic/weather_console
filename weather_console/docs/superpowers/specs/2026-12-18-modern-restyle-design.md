# Modern Minimal Restyle: Design

Status: approved by the user (2026-12-18), with the Dashboard unit kept on the value's line. Visual drafts: the "Weather Console style guide" artifact in the Delta thread.

## Intent

The console looks like an embedded prototype: pure black background, fully saturated primaries, white 1px outlines on everything, a blocky scaled 6x8 bitmap font, and a thin aliased graph line. The goal is a modern, minimal look that shows only the information needed. The 800x480 display is small, so decoration is limited to a few well-placed flourishes.

## Goals

- Dark slate palette with muted accents, soft gray secondary text, and white (or near-white) reserved for key values.
- No outlines or frames. Surfaces and spacing separate elements.
- Smooth proportional fonts (Adafruit GFX FreeSans) instead of the scaled bitmap font.
- Graph flourishes: thicker line, latest-point dot, two faint gridlines carrying the min/max labels.
- Drawer, Dashboard and Settings restyled to match.

## Non-goals

- No layout changes: nav bar height, drawer width/rows, Settings button geometry and Dashboard card positions stay as they are, so touch hit-testing is untouched.
- No new data, screens, settings or gestures.
- No anti-aliasing, area fill under the line, or animation.
- No change to `data_manager`, `settings_manager`, or IoT Cloud code.

## Anti-goals

- Anything that adds clutter or reduces readability on the small screen.
- New flicker on redraw, or a visible slowdown of pan/zoom.
- Touch targets that drift from what is drawn.

## Constraints

- Colors are RGB565 `COLOR_*` constants in `display_manager.h` (no theme system), and stay that way.
- Per `CLAUDE.md`: layout math is duplicated between drawing and touch handling in three places; this change must not move any hit area. `drawNavBar()` must still be called explicitly on view, drawer, screen, zoom and pan changes. Full-screen draws must still clear the `x = 0..GRAPH_MARGIN` strip.
- The GFX fonts contain printable ASCII only, so there is no degree sign. Units stay "F"/"C" as today; a small hand-drawn degree circle is an optional flourish.
- No automated tests. Verification is compiling and exercising the UI on the Giga.

## Approaches considered

- **A. Restyle only.** Palette, no outlines, fonts; graph unchanged. Lowest risk, but the graph still looks dated.
- **B. Restyle plus cleaner graph.** A plus thicker line, end dot, faint gridlines, accent-bar drawer. **Chosen** by the user.
- **C. Rework layout.** Remove the nav bar and float the hamburger over the graph (about 10% more graph height). Most minimal, but it changes layout math in all three places that must agree. Deferred; could be a later step.

## Design

### Palette (new `COLOR_*` constants, RGB565 computed from the hex values)

| Role | Hex |
|------|-----|
| Background | `#10151C` |
| Surface (drawer, cards, unselected pills) | `#1A212B` |
| Surface active (active drawer row) | `#252E3B` |
| Grid | `#222B36` |
| Text | `#E6EAF0` |
| Muted text | `#8A94A3` |
| Temperature | `#FF7A66` |
| Humidity | `#3FD0B5` |
| Pressure | `#6CA8FF` (also the selected-pill fill) |

Old constants that become unused (`COLOR_TITLE_BG`, `COLOR_NAV_BG`, `COLOR_BUTTON_*`, `COLOR_NAV_ACTIVE`) are removed or repurposed.

### Fonts

| Use | Font |
|-----|------|
| Current value on graph | FreeSansBold24pt7b |
| Dashboard values | FreeSansBold18pt7b |
| Nav title, drawer rows, Settings labels and pills, card labels | FreeSans12pt7b |
| Average, axis values, zoom count, units | FreeSans9pt7b |

GFX fonts position text by baseline, not top-left. A small text helper (draw at x/y with left, center or right alignment, using `getTextBounds`) replaces scattered `setCursor` arithmetic and the `length * 18` width estimate on the Dashboard. Text that is redrawn over changing values clears its bounding area first.

### Screens

- **Nav bar:** background color, no fill. Hamburger/X in text color. Title 12pt, average 9pt muted. When zoomed, a muted "shown/total" count is right-aligned in the nav bar. (This replaces the "Zoom: n/N" label inside the graph.)
- **Graph:** no frame. Gridlines at the visible max and min, 2px in grid color, with 9pt muted labels right-aligned above each. The existing left margin strip is no longer used for axis labels but is still cleared. Line is 3px in the accent color, with a 5px dot and darker ring at the latest point. The current value sits top-left in 24pt bold accent with a small muted unit. "Waiting for data..." is centered in muted text.
- **Drawer:** surface fill, no row outlines. Active row gets the active surface fill, a 4px accent bar on its left edge and white text; inactive rows use muted text. Sensor rows get a colored dot; Dashboard and Settings keep a small icon (grid, gear). The gear is redrawn as a ring with eight teeth (four on the axes, four diagonal, drawn as small filled circles or triangles) so it reads clearly at about 24px; `drawGearIcon()` is updated accordingly.
- **Dashboard:** three filled rounded cards (12px radius, no outline) at the existing positions. Each has an accent dot plus muted label, a bold accent value with its unit on the same line (unit in smaller 12pt muted text, sharing the value's baseline; the pair is centered together using measured widths), and a muted "avg of all samples" caption.
- **Settings:** labels in text color. Pills are the same 150x50 size and 20px gap as today but fully rounded: selected is pressure-blue with dark text, unselected is surface fill with muted text. No outlines.

## Left to the builder

- Exact RGB565 values and the exact pixel offsets for baselines and text clearing.
- Whether the end-dot ring and the degree circle are worth their redraw cost on hardware.
- Checking the graph line against the big current-value readout when the line passes near the top-left; shift the readout or reduce its size if they collide.
- Line thickness implementation (parallel offset lines vs a thick-line helper), judged by look and speed on the Giga.
- Updating `CLAUDE.md` where it describes colors, outlines and the zoom label.

## Verification

Compile with `arduino-cli compile --fqbn arduino:mbed_giga:giga .`, then on hardware check every screen, drawer open/close, view switching, pinch-zoom/pan, the zoom count in the nav bar, and the Settings pills (selected state and touch). Watch for flicker, leftover pixels in the left strip, and slow redraws during pan.
