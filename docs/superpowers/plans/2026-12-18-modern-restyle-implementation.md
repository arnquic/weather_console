# Modern Minimal Restyle Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Restyle every screen of the weather console to the approved dark, minimal look: new palette, no outlines, smooth FreeSans fonts, and a cleaner graph.

**Architecture:** Visual changes only, almost entirely in `display_manager.cpp` and `display_manager.h`. A small `drawText()` helper wraps the GFX font calls (baseline placement, alignment, measured width) and every screen's drawing code is moved onto it plus the new color constants. `handleTouch()` and all hit-test constants are not touched.

**Tech Stack:** Arduino sketch for Giga Display, `Arduino_GigaDisplay_GFX` (an `Adafruit_GFX` subclass), Adafruit GFX `Fonts/FreeSans*.h`, `arduino-cli`.

**Spec:** `docs/superpowers/specs/2026-12-18-modern-restyle-design.md`; visual drafts are in the "Weather Console style guide" artifact in the Delta thread.

## Global Constraints

- Layout and touch areas do not move: `NAV_HEIGHT 50`, `GRAPH_MARGIN 20`, `DRAWER_WIDTH 220`, 5 drawer rows of `graphHeight / 5`, `SETTINGS_BUTTON_*` (150x50, gap 20), Dashboard card positions. `handleTouch()` is not edited.
- No outlines or frames anywhere.
- Colors stay RGB565 `COLOR_*` constants in `display_manager.h`.
- GFX fonts hold printable ASCII only: no degree sign. Units stay "F", "C", "%", "hPa", "mmHg", "psi".
- Fonts: current value `FreeSansBold24pt7b`; Dashboard values `FreeSansBold18pt7b`; titles, drawer rows, Settings labels/pills, card labels `FreeSans12pt7b`; average, axis values, zoom count, units, captions `FreeSans9pt7b`.
- Per `CLAUDE.md`: every full-screen draw must clear the `x = 0..GRAPH_MARGIN` strip; `drawNavBar()` is still called explicitly on view/drawer/screen/zoom/pan changes.
- Each content draw (`drawGraph`, `drawSettingsScreen`, `drawDashboardScreen`) clears the whole content region `fillRect(0, graphY, SCREEN_WIDTH, graphHeight, COLOR_BACKGROUND)` itself, since there is no frame left to bound it. Every text redraw happens inside a region that is cleared in full first (nav bar fill or content clear), so `drawText()` does not clear anything itself.
- There is no test framework. "Verify" means compiling and looking at the screen on the Giga; each task lists what to look for.
- Commits end with `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`.

## Review Focus

- Pressing a drawer row, closing the drawer, and switching screens must leave no leftover drawer pixels at `x < 220` (clear covers the full width). Check from every screen to every screen.
- Flat data (`valueRange <= 0.001`): gridlines and labels still draw, the line does not, and nothing crashes or divides by zero.
- Zoom count appears in the nav bar only when `zoomLevel < dataCount` on the graph screen, and disappears on un-zoom without leftover text (the nav bar is refilled on every `drawNavBar()`).
- The big current value must not be hidden by or hide the line when the line is near the top-left; check with real data and adjust size or position if it collides.
- Long values (`1013.2 hPa`, `1012.8 hPa` on a card) stay inside their card/screen using measured widths, not character counts.

---

## File Structure

- Modify `display_manager.h`: new palette constants (old ones removed in Task 7).
- Modify `display_manager.cpp`: font includes, `drawText()` helper, and restyle of `drawStaticElements`, `drawNavBar`, `drawGearIcon`, `drawDrawer`, `drawSettingsScreen`, `drawDashboardScreen`, `drawGraph`.
- Modify `CLAUDE.md`: describe the new style (Task 7).

### Task 1: Palette, font includes, `drawText()` helper

**Files:**
- Modify: `display_manager.h` (Colors section)
- Modify: `display_manager.cpp` (top of file, after the globals)

**Interfaces:**
- Produces, in `display_manager.h`:
  `COLOR_BACKGROUND 0x10A3`, `COLOR_SURFACE 0x1905`, `COLOR_SURFACE_ACTIVE 0x2167`, `COLOR_GRID 0x2146`, `COLOR_TEXT 0xE75E`, `COLOR_MUTED 0x8CB4`, `COLOR_TEMP_LINE 0xFBCC`, `COLOR_HUMIDITY_LINE 0x3E96`, `COLOR_PRESSURE_LINE 0x6D5F`, `COLOR_PILL_ACTIVE 0x6D5F`. (RGB565 of the spec's hex values.) The old `COLOR_TITLE_BG`, `COLOR_NAV_BG`, `COLOR_BUTTON_BG`, `COLOR_BUTTON_ACTIVE`, `COLOR_NAV_ACTIVE` stay for now so unmigrated code compiles.
- Produces, in `display_manager.cpp` (file-local, defined before first use):
  `enum TextAlign { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };`
  `static int drawText(const String& text, int x, int baselineY, const GFXfont* font, uint16_t color, TextAlign align = ALIGN_LEFT);` returns the text's pixel width.
  `static int textWidth(const String& text, const GFXfont* font);`

- [ ] **Step 1:** In `display_manager.h`, change `COLOR_BACKGROUND`, `COLOR_TEXT`, `COLOR_TEMP_LINE`, `COLOR_HUMIDITY_LINE`, `COLOR_PRESSURE_LINE` to the values above and add `COLOR_SURFACE`, `COLOR_SURFACE_ACTIVE`, `COLOR_GRID`, `COLOR_MUTED`, `COLOR_PILL_ACTIVE`.
- [ ] **Step 2:** In `display_manager.cpp`, add `#include <Fonts/FreeSans9pt7b.h>`, `FreeSans12pt7b.h`, `FreeSansBold18pt7b.h`, `FreeSansBold24pt7b.h` (this is the only translation unit that includes them).
- [ ] **Step 3:** Implement `textWidth()` and `drawText()` with `display.setFont(font)` and `display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h)`. Left-aligned draws start at `x`; center and right align use the measured `w` (and `x1`) so the visible text, not the cursor, is centered or right-ended at `x`. `drawText()` sets the cursor at `(x, baselineY)`, sets color, prints, then calls `display.setFont()` to restore the default font so not-yet-migrated bitmap-font code keeps working.
- [ ] **Step 4:** Compile: `arduino-cli compile --fqbn arduino:mbed_giga:giga .` Expected: exit 0 and a "Sketch uses ... bytes" line (an unused-static warning for `drawText` is fine until Task 2).
- [ ] **Step 5:** Commit: `git add display_manager.h display_manager.cpp && git commit -m "Add slate palette constants and drawText helper for GFX fonts"`.

### Task 2: Nav bar and static frame

**Files:** Modify `display_manager.cpp` (`drawStaticElements`, `drawNavBar`, `drawHamburgerIcon`, `drawCloseIcon`).

**Interfaces:** Consumes `drawText`, `textWidth`, `COLOR_*` from Task 1.

- [ ] **Step 1:** `drawStaticElements()`: fill the screen with `COLOR_BACKGROUND`, call `drawNavBar()`, and remove the frame `drawRect`.
- [ ] **Step 2:** `drawNavBar()`: fill the bar with `COLOR_BACKGROUND` (not `COLOR_NAV_BG`). Title at `x = ICON_TAP_WIDTH`, baseline about 33, `FreeSans12pt7b`, `COLOR_TEXT`: "Settings", "Dashboard", or the view label. On graph views, draw the average after it ("72.4 F avg", same string as today) in `FreeSans9pt7b` `COLOR_MUTED` at `ICON_TAP_WIDTH + titleWidth + 12`. When `getZoomLevel() < getDataCount()` on the graph screen, right-align `"<min(zoomLevel,dataCount)>/<dataCount>"` at `SCREEN_WIDTH - 20` in `FreeSans9pt7b` muted. Hamburger bars and X lines stay `COLOR_TEXT`; give the bars rounded ends by drawing each with `fillRoundRect` radius 2.
- [ ] **Step 3:** Compile as in Task 1. Expected: exit 0.
- [ ] **Step 4:** Upload (`arduino-cli compile --fqbn arduino:mbed_giga:giga --upload -p <port> .`) and check: nav bar blends into the background, title and average are in the new font, no white frame under it, zoom count appears only while zoomed (pinch to try). The graph and drawer still use the old look at this point.
- [ ] **Step 5:** Commit: `git commit -am "Restyle nav bar: flat background, FreeSans title and average, zoom count"`.

### Task 3: Graph

**Files:** Modify `display_manager.cpp` (`drawGraph`; add `drawThickLine`).

**Interfaces:**
- Produces: `static void drawThickLine(int x1, int y1, int x2, int y2, uint16_t color);` a 3px line (e.g. draw the line at offsets `(0,0)`, `(±1,0)`, `(0,±1)`).
- Consumes: `drawText`, `textWidth`, `getViewColor`, `convertForCurrentView`, `getViewUnit`.

- [ ] **Step 1:** At the top of `drawGraph()`, replace the interior clear with `display.fillRect(0, graphY, SCREEN_WIDTH, graphHeight, COLOR_BACKGROUND)` (covers the left strip and the drawer leftovers). Remove both `drawRect` frame calls and the separate left-strip clear.
- [ ] **Step 2:** Define `plotTop = graphY + 8` and `plotBottom = graphY + graphHeight - 8`. Map values with `y = plotBottom - (value - minValue) / valueRange * (plotBottom - plotTop)` (replacing the `graphHeight - 2` mapping, including the single-point branch and the `constrain` bounds). Draw 2px gridlines in `COLOR_GRID` at `plotTop` and `plotBottom` across `x = GRAPH_MARGIN .. GRAPH_MARGIN + graphWidth` before the line. Draw them even when there is no valid range (flat data), but not when `dataCount == 0`.
- [ ] **Step 3:** Draw max and min labels (`convertForCurrentView`, one decimal) in `FreeSans9pt7b` `COLOR_MUTED`, right-aligned at `GRAPH_MARGIN + graphWidth - 6`, baseline 4px above their gridline.
- [ ] **Step 4:** Draw segments with `drawThickLine`. Draw the latest-point marker at the last visible point: `fillCircle` radius 8 in `COLOR_BACKGROUND`, then radius 5 in the accent color. Keep the existing single-point branch, restyled the same way.
- [ ] **Step 5:** Current value: `String(value, 1)` in `FreeSansBold24pt7b` accent color at `x = GRAPH_MARGIN + 14`, baseline about `graphY + 50` (adjust so the digits sit about 14px below `graphY`), followed by the unit in `FreeSans12pt7b` `COLOR_MUTED` at `valueWidth + 4` (a tight 4px gap, using the measured width from `textWidth()`), same baseline. Remove the old "Zoom: n/N" label (it moved to the nav bar in Task 2). "Waiting for data..." becomes `FreeSans12pt7b` muted, centered at `SCREEN_WIDTH / 2`.
- [ ] **Step 6:** Compile. Expected: exit 0.
- [ ] **Step 7:** Upload and check each of the three views: no frame, two faint gridlines holding the max/min labels, thick accent line, dot at the right end, readable big value. Pan and pinch: nothing flickers or leaves trails. Look at the case where the line passes near the top-left and adjust the value position or size if it collides.
- [ ] **Step 8:** Commit: `git commit -am "Restyle graph: gridlines, thick line, end dot, FreeSans value"`.

### Task 4: Drawer and gear icon

**Files:** Modify `display_manager.cpp` (`drawDrawer`, `drawGearIcon`).

**Interfaces:** `drawGearIcon(int cx, int cy, uint16_t color, uint16_t bgColor)` keeps its signature and now draws a ring plus 8 teeth.

- [ ] **Step 1:** `drawDrawer()`: fill the panel `COLOR_SURFACE`. Rows keep the exact same y positions and `rowHeight = graphHeight / 5`. No outlines. Active row: `COLOR_SURFACE_ACTIVE` fill, 4px bar at `x = 0` (the row's view color for sensor rows, `COLOR_PILL_ACTIVE` for Dashboard and Settings), text `COLOR_TEXT`; inactive text `COLOR_MUTED`. Labels `FreeSans12pt7b`, baseline `rowY + rowHeight / 2 + 7`, `x = 48` for sensor rows (after a 10px colored dot at `x = 30`) and `x = 54` for Dashboard and Settings.
- [ ] **Step 2:** Dashboard row icon: four 8x8 rounded squares (2x2 grid) at `x = 21..40`, in the row's text color. Settings row icon: `drawGearIcon(30, rowCenterY, fg, rowBg)`.
- [ ] **Step 3:** `drawGearIcon()`: filled ring (outer radius `GEAR_ICON_RADIUS`, hole about half that in `bgColor`), four axis teeth as 4x4 rects, four diagonal teeth as radius-2 filled circles at roughly `(±7, ±7)`. Keep it inside about 24px.
- [ ] **Step 4:** Compile. Expected: exit 0.
- [ ] **Step 5:** Upload and check: open the drawer from each screen; active row styling, dots, grid and gear icons; tap each row (hit areas unchanged); closing leaves no drawer pixels.
- [ ] **Step 6:** Commit: `git commit -am "Restyle drawer: flat rows, accent bar, dots, eight-tooth gear"`.

### Task 5: Dashboard

**Files:** Modify `display_manager.cpp` (`drawDashboardScreen`).

- [ ] **Step 1:** Replace the clear with `fillRect(0, graphY, SCREEN_WIDTH, graphHeight, COLOR_BACKGROUND)`; remove both frame `drawRect` calls; "Waiting for data..." as in Task 3.
- [ ] **Step 2:** Keep the existing card geometry. Cards: `fillRoundRect(..., 12, COLOR_SURFACE)`, no outline. Each card: 10px accent dot at `(cardX + 26, cardTop + 32)`, label `FreeSans12pt7b` muted at `cardX + 40`, baseline `cardTop + 39`. Value (`String(x, 1)`) in `FreeSansBold18pt7b` accent color and unit in `FreeSans12pt7b` `COLOR_MUTED` on the same baseline (`cardTop + cardHeight / 2 + 14`) with a tight 4px gap; center the pair by measured widths with `textWidth()` (replacing the `length * 18` estimate). Caption "avg of all samples" in `FreeSans9pt7b` muted, centered, baseline `cardTop + cardHeight - 20`.
- [ ] **Step 3:** Compile. Expected: exit 0.
- [ ] **Step 4:** Upload and check: three filled cards, value and unit on one line with the unit smaller and muted, `1012.8 hPa`, `759.6 mmHg` and `14.7 psi` (switch units in Settings) all stay inside their card, no leftover drawer pixels when arriving from the drawer.
- [ ] **Step 5:** Commit: `git commit -am "Restyle Dashboard: filled cards, inline smaller unit"`.

### Task 6: Settings

**Files:** Modify `display_manager.cpp` (`drawSettingsScreen`).

- [ ] **Step 1:** Replace the clear and remove the frame as in Task 5. Row labels: `FreeSans12pt7b` `COLOR_TEXT` at `x = GRAPH_MARGIN + 20`, baseline `rowTop + 34`.
- [ ] **Step 2:** Pills use the same `buttonX`/`buttonY`/size math as before (do not change `SETTINGS_BUTTON_*`): `fillRoundRect(buttonX, buttonY, SETTINGS_BUTTON_WIDTH, SETTINGS_BUTTON_HEIGHT, SETTINGS_BUTTON_HEIGHT / 2, color)` with `COLOR_PILL_ACTIVE` for the selected option and `COLOR_SURFACE` for the others, no outline. Option text `FreeSans12pt7b`, centered at `buttonX + SETTINGS_BUTTON_WIDTH / 2`, baseline `buttonY + 32`, in `COLOR_BACKGROUND` for the selected pill (bold look from contrast) and `COLOR_MUTED` for the others.
- [ ] **Step 3:** Compile. Expected: exit 0.
- [ ] **Step 4:** Upload and check: tap every option in all three rows; the selected pill changes and the setting persists after a reboot; no leftover pixels from the drawer.
- [ ] **Step 5:** Commit: `git commit -am "Restyle Settings: rounded pills, FreeSans labels"`.

### Task 7: Cleanup and documentation

**Files:** Modify `display_manager.h`, `display_manager.cpp`, `CLAUDE.md`.

- [ ] **Step 1:** Run `grep -n "COLOR_TITLE_BG\|COLOR_NAV_BG\|COLOR_BUTTON_BG\|COLOR_BUTTON_ACTIVE\|COLOR_NAV_ACTIVE\|setTextSize\|drawRect" display_manager.cpp display_manager.h`. Expected after cleanup: no matches except the `#define` lines you are about to delete. Remove the five unused constants and any leftover bitmap-font or outline code.
- [ ] **Step 2:** Update `CLAUDE.md`: new palette names, "no outlines/frames", the `drawText()` helper and baseline-based font positioning, content draws clearing the full `SCREEN_WIDTH` region, the zoom count living in the nav bar, the eight-tooth gear, and the pills. Remove statements that no longer hold (frame restore, left-margin Y-axis labels, "Zoom:" label in the graph).
- [ ] **Step 3:** Compile: `arduino-cli compile --fqbn arduino:mbed_giga:giga .`. Expected: exit 0, no new warnings.
- [ ] **Step 4:** Upload and do a full pass on the hardware: all three graph views, zoom and pan, drawer open/close from each screen, every row, Dashboard, every Settings option, "waiting for data" state if reachable. Watch for flicker, leftover pixels in the left strip, and slow redraws during pan.
- [ ] **Step 5:** Commit: `git commit -am "Remove unused colors and update CLAUDE.md for the new style"`.

## Self-review notes

- Spec coverage: palette (T1), fonts and helper (T1), nav bar and zoom count (T2), graph flourishes and gridlines (T3), drawer and gear (T4), Dashboard with inline unit (T5), Settings pills (T6), docs and cleanup (T7). The optional hand-drawn degree circle is deliberately left out (YAGNI; the spec marks it optional).
- One decision the spec left open: gridlines sit 8px inside the graph region, and the plot maps min and max onto them (`plotTop`/`plotBottom`) so the labels are true.
- Types and names are consistent across tasks: `drawText`, `textWidth`, `TextAlign`, `drawThickLine`, `drawGearIcon`.
