#include "display_manager.h"
#include "data_manager.h"
#include "settings_manager.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

GigaDisplay_GFX display;
Arduino_GigaDisplayTouch touchDetector;

static ViewMode currentView = VIEW_TEMP;
static bool redrawNeeded = true;
static bool drawerOpen = false;
static ScreenMode currentScreen = SCREEN_GRAPH;

// Point under the user's finger while scrubbing the graph: 0 = oldest visible
// sample, dataCount-1 = newest. -1 means not scrubbing (show the latest reading).
static int scrubIndex = -1;

// How long after the finger lifts before the graph returns to the latest reading.
#define SCRUB_RELEASE_MS 50

enum TextAlign { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };

// Width in pixels of the visible text when drawn in `font`.
static int textWidth(const String& text, const GFXfont* font) {
  int16_t x1, y1;
  uint16_t w, h;
  display.setFont(font);
  display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  display.setFont();
  return w;
}

// Draws `text` with its baseline at baselineY. `x` is the left edge, center,
// or right edge of the visible text depending on `align`. Returns the width.
// Does not clear anything behind the text; callers clear their region first.
static int drawText(const String& text, int x, int baselineY, const GFXfont* font,
                    uint16_t color, TextAlign align = ALIGN_LEFT) {
  int16_t x1, y1;
  uint16_t w, h;
  display.setFont(font);
  display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

  int left = x - x1;
  if(align == ALIGN_CENTER) left = x - (int)w / 2 - x1;
  else if(align == ALIGN_RIGHT) left = x - (int)w - x1;

  display.setTextColor(color);
  display.setCursor(left, baselineY);
  display.print(text);
  display.setFont();
  return w;
}

static uint16_t getViewColor(ViewMode view) {
  switch(view) {
    case VIEW_TEMP:     return COLOR_TEMP_LINE;
    case VIEW_HUMIDITY: return COLOR_HUMIDITY_LINE;
    case VIEW_PRESSURE: return COLOR_PRESSURE_LINE;
  }
  return COLOR_TEXT;
}

static const char* getViewLabel(ViewMode view) {
  switch(view) {
    case VIEW_TEMP:     return "Temperature";
    case VIEW_HUMIDITY: return "Humidity";
    case VIEW_PRESSURE: return "Pressure";
  }
  return "";
}

static String getViewUnit(ViewMode view) {
  switch(view) {
    case VIEW_TEMP:
      return (getTemperatureUnit() == TEMP_UNIT_C) ? "C" : "F";
    case VIEW_HUMIDITY:
      return "%";
    case VIEW_PRESSURE:
      switch(getPressureUnit()) {
        case PRESSURE_UNIT_MMHG: return "mmHg";
        case PRESSURE_UNIT_PSI:  return "psi";
        default:                 return "hPa";
      }
  }
  return "";
}

static float convertTempForDisplay(float rawF) {
  return (getTemperatureUnit() == TEMP_UNIT_C) ? (rawF - 32) * 5.0 / 9.0 : rawF;
}

static float convertPressureForDisplay(float rawHpa) {
  switch(getPressureUnit()) {
    case PRESSURE_UNIT_MMHG: return rawHpa * 0.750062;
    case PRESSURE_UNIT_PSI:  return rawHpa * 0.0145038;
    default:                 return rawHpa; // hPa
  }
}

static float convertForCurrentView(ViewMode view, float rawValue) {
  switch(view) {
    case VIEW_TEMP:     return convertTempForDisplay(rawValue);
    case VIEW_PRESSURE: return convertPressureForDisplay(rawValue);
    default:            return rawValue; // Humidity: no conversion
  }
}

void initDisplay() {
  display.begin();
  display.setRotation(1);
  display.fillScreen(COLOR_BACKGROUND);
  touchDetector.begin();
}

ViewMode getCurrentView() {
  return currentView;
}

void setCurrentView(ViewMode view) {
  currentView = view;
}

ScreenMode getCurrentScreen() {
  return currentScreen;
}

bool needsRedraw() {
  return redrawNeeded;
}

void clearRedrawFlag() {
  redrawNeeded = false;
}

void setRedrawFlag() {
  redrawNeeded = true;
}

void drawStaticElements() {
  display.fillScreen(COLOR_BACKGROUND);
  drawNavBar();
}

void drawNavBar() {
  display.fillRect(0, TITLE_HEIGHT, SCREEN_WIDTH, NAV_HEIGHT, COLOR_BACKGROUND);

  if(drawerOpen) {
    drawCloseIcon();
  } else {
    drawHamburgerIcon();
  }

  const int baseline = 33;

  if(currentScreen == SCREEN_SETTINGS) {
    drawText("Settings", ICON_TAP_WIDTH, baseline, &FreeSans12pt7b, COLOR_TEXT);
    return;
  }

  if(currentScreen == SCREEN_DASHBOARD) {
    drawText("Dashboard", ICON_TAP_WIDTH, baseline, &FreeSans12pt7b, COLOR_TEXT);
    return;
  }

  String unit = getViewUnit(currentView);
  float avgValue;
  getAverageValue(&avgValue);
  float displayAvg = convertForCurrentView(currentView, avgValue);

  int titleWidth = drawText(getViewLabel(currentView), ICON_TAP_WIDTH, baseline,
                            &FreeSans12pt7b, COLOR_TEXT);
  drawText(String(displayAvg, 1) + " " + unit + " avg",
           ICON_TAP_WIDTH + titleWidth + 12, baseline, &FreeSans9pt7b, COLOR_MUTED);
}

void drawHamburgerIcon() {
  for(int i = 0; i < 3; i++) {
    int barY = ICON_Y + i * (ICON_BAR_HEIGHT + ICON_BAR_GAP);
    display.fillRoundRect(ICON_MARGIN, barY, ICON_SIZE, ICON_BAR_HEIGHT, 2, COLOR_TEXT);
  }
}

void drawCloseIcon() {
  int iconHeight = 3 * ICON_BAR_HEIGHT + 2 * ICON_BAR_GAP;
  int x1 = ICON_MARGIN;
  int y1 = ICON_Y;
  int x2 = ICON_MARGIN + iconHeight;
  int y2 = ICON_Y + iconHeight;

  for(int offset = -1; offset <= 1; offset++) {
    display.drawLine(x1 + offset, y1, x2 + offset, y2, COLOR_TEXT);
    display.drawLine(x2 + offset, y1, x1 + offset, y2, COLOR_TEXT);
  }
}

void drawGearIcon(int cx, int cy, uint16_t color, uint16_t bgColor) {
  // Ring
  display.fillCircle(cx, cy, GEAR_ICON_RADIUS, color);
  display.fillCircle(cx, cy, GEAR_ICON_RADIUS / 2, bgColor);

  // Four teeth on the axes
  int toothSize = 4;
  display.fillRect(cx - toothSize / 2, cy - GEAR_ICON_RADIUS - toothSize / 2, toothSize, toothSize, color);
  display.fillRect(cx - toothSize / 2, cy + GEAR_ICON_RADIUS - toothSize / 2, toothSize, toothSize, color);
  display.fillRect(cx - GEAR_ICON_RADIUS - toothSize / 2, cy - toothSize / 2, toothSize, toothSize, color);
  display.fillRect(cx + GEAR_ICON_RADIUS - toothSize / 2, cy - toothSize / 2, toothSize, toothSize, color);

  // Four diagonal teeth
  int d = (GEAR_ICON_RADIUS * 7) / 10 + 1;
  display.fillCircle(cx - d, cy - d, 2, color);
  display.fillCircle(cx + d, cy - d, 2, color);
  display.fillCircle(cx - d, cy + d, 2, color);
  display.fillCircle(cx + d, cy + d, 2, color);
}

// 2x2 grid icon for the Dashboard row
static void drawGridIcon(int cx, int cy, uint16_t color) {
  display.fillRoundRect(cx - 10, cy - 10, 9, 9, 2, color);
  display.fillRoundRect(cx + 1,  cy - 10, 9, 9, 2, color);
  display.fillRoundRect(cx - 10, cy + 1,  9, 9, 2, color);
  display.fillRoundRect(cx + 1,  cy + 1,  9, 9, 2, color);
}

void drawDrawer() {
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;
  int rowHeight = graphHeight / 5;
  const int iconCx = 30;
  const int barWidth = 4;

  display.fillRect(0, graphY, DRAWER_WIDTH, graphHeight, COLOR_SURFACE);

  // Row 0: Dashboard (no single view color; uses the neutral accent)
  {
    int rowY = graphY;
    bool active = (currentScreen == SCREEN_DASHBOARD);
    uint16_t bg = active ? COLOR_SURFACE_ACTIVE : COLOR_SURFACE;
    uint16_t fg = active ? COLOR_TEXT : COLOR_MUTED;
    display.fillRect(0, rowY, DRAWER_WIDTH, rowHeight, bg);
    if(active) display.fillRect(0, rowY, barWidth, rowHeight, COLOR_PILL_ACTIVE);
    drawGridIcon(iconCx, rowY + rowHeight / 2, fg);
    drawText("Dashboard", 54, rowY + rowHeight / 2 + 7, &FreeSans12pt7b, fg);
  }

  ViewMode views[3] = { VIEW_TEMP, VIEW_HUMIDITY, VIEW_PRESSURE };

  for(int i = 0; i < 3; i++) {
    int rowY = graphY + (i + 1) * rowHeight;
    bool active = (currentScreen == SCREEN_GRAPH && views[i] == currentView);
    uint16_t accentColor = getViewColor(views[i]);

    display.fillRect(0, rowY, DRAWER_WIDTH, rowHeight,
                     active ? COLOR_SURFACE_ACTIVE : COLOR_SURFACE);
    if(active) display.fillRect(0, rowY, barWidth, rowHeight, accentColor);
    display.fillCircle(iconCx, rowY + rowHeight / 2, 5, accentColor);
    drawText(getViewLabel(views[i]), 48, rowY + rowHeight / 2 + 7,
             &FreeSans12pt7b, active ? COLOR_TEXT : COLOR_MUTED);
  }

  // Settings row (5th row)
  {
    int rowY = graphY + 4 * rowHeight;
    bool active = (currentScreen == SCREEN_SETTINGS);
    uint16_t bg = active ? COLOR_SURFACE_ACTIVE : COLOR_SURFACE;
    uint16_t fg = active ? COLOR_TEXT : COLOR_MUTED;
    display.fillRect(0, rowY, DRAWER_WIDTH, rowHeight, bg);
    if(active) display.fillRect(0, rowY, barWidth, rowHeight, COLOR_PILL_ACTIVE);
    drawGearIcon(iconCx, rowY + rowHeight / 2, fg, bg);
    drawText("Settings", 54, rowY + rowHeight / 2 + 7, &FreeSans12pt7b, fg);
  }
}

struct SettingRow {
  const char* label;
  const char** options;
  uint8_t optionCount;
  uint8_t currentIndex;
  void (*onSelect)(uint8_t index);
};

static void applyTempUnit(uint8_t i)     { setTemperatureUnit((TemperatureUnit)i); }
static void applyPressureUnit(uint8_t i) { setPressureUnit((PressureUnit)i); }

static void getSettingRows(SettingRow rows[2]) {
  static const char* tempOpts[]     = {"F", "C"};
  static const char* pressureOpts[] = {"hPa", "mmHg", "psi"};

  rows[0] = { "Temperature Unit", tempOpts,     2, (uint8_t)getTemperatureUnit(), applyTempUnit };
  rows[1] = { "Pressure Unit",    pressureOpts, 3, (uint8_t)getPressureUnit(),    applyPressureUnit };
}

void drawSettingsScreen() {
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;

  // Clear the whole content region (covers the left strip and drawer leftovers)
  display.fillRect(0, TITLE_HEIGHT + NAV_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT - (TITLE_HEIGHT + NAV_HEIGHT), COLOR_BACKGROUND);

  SettingRow rows[2];
  getSettingRows(rows);

  for(int r = 0; r < 2; r++) {
    int rowTop = graphY + r * SETTINGS_ROW_HEIGHT;

    drawText(rows[r].label, GRAPH_MARGIN + 20, rowTop + 34, &FreeSans12pt7b, COLOR_TEXT);

    int buttonY = rowTop + SETTINGS_BUTTON_Y_OFFSET;

    for(int i = 0; i < rows[r].optionCount; i++) {
      int buttonX = GRAPH_MARGIN + SETTINGS_BUTTON_X_OFFSET +
                    i * (SETTINGS_BUTTON_WIDTH + SETTINGS_BUTTON_GAP);
      bool active = (i == rows[r].currentIndex);

      display.fillRoundRect(buttonX, buttonY, SETTINGS_BUTTON_WIDTH, SETTINGS_BUTTON_HEIGHT,
                            SETTINGS_BUTTON_HEIGHT / 2,
                            active ? COLOR_PILL_ACTIVE : COLOR_SURFACE);

      drawText(rows[r].options[i], buttonX + SETTINGS_BUTTON_WIDTH / 2, buttonY + 32,
               &FreeSans12pt7b, active ? COLOR_BACKGROUND : COLOR_MUTED, ALIGN_CENTER);
    }
  }
}

void drawDashboardScreen() {
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;
  int graphWidth = SCREEN_WIDTH - 2 * GRAPH_MARGIN;

  // Clear the whole content region (covers the left strip and drawer leftovers)
  display.fillRect(0, TITLE_HEIGHT + NAV_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT - (TITLE_HEIGHT + NAV_HEIGHT), COLOR_BACKGROUND);

  if(getDataCount() == 0) {
    drawText("Waiting for data...", SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2,
             &FreeSans12pt7b, COLOR_MUTED, ALIGN_CENTER);
    return;
  }

  float tempAvg, humidityAvg, pressureAvg;
  getFullBufferAverages(&tempAvg, &humidityAvg, &pressureAvg);

  ViewMode views[3] = { VIEW_TEMP, VIEW_HUMIDITY, VIEW_PRESSURE };
  float rawAverages[3] = { tempAvg, humidityAvg, pressureAvg };

  int cardsLeft = GRAPH_MARGIN + GRAPH_MARGIN;
  int cardsWidth = graphWidth - 2 * GRAPH_MARGIN;
  int cardWidth = (cardsWidth - 2 * DASHBOARD_CARD_GAP) / 3;
  int cardHeight = graphHeight - 2 * GRAPH_MARGIN;
  int cardTop = graphY + GRAPH_MARGIN;

  for(int i = 0; i < 3; i++) {
    int cardX = cardsLeft + i * (cardWidth + DASHBOARD_CARD_GAP);
    uint16_t accentColor = getViewColor(views[i]);

    display.fillRoundRect(cardX, cardTop, cardWidth, cardHeight, 12, COLOR_SURFACE);

    display.fillCircle(cardX + 26, cardTop + 32, 5, accentColor);
    drawText(getViewLabel(views[i]), cardX + 40, cardTop + 39, &FreeSans12pt7b, COLOR_MUTED);

    // Value and unit share a baseline; the pair is centered by measured width.
    String valueText = String(convertForCurrentView(views[i], rawAverages[i]), 1);
    String unitText = getViewUnit(views[i]);
    int valueWidth = textWidth(valueText, &FreeSansBold18pt7b);
    int unitWidth = textWidth(unitText, &FreeSans12pt7b);
    int pairWidth = valueWidth + 4 + unitWidth;
    int startX = cardX + (cardWidth - pairWidth) / 2;
    if(startX < cardX + 10) startX = cardX + 10;
    int baseline = cardTop + cardHeight / 2 + 14;

    drawText(valueText, startX, baseline, &FreeSansBold18pt7b, accentColor);
    drawText(unitText, startX + valueWidth + 4, baseline, &FreeSans12pt7b, COLOR_MUTED);

    drawText("avg of all samples", cardX + cardWidth / 2, cardTop + cardHeight - 20,
             &FreeSans9pt7b, COLOR_MUTED, ALIGN_CENTER);
  }
}

// 3px line: the segment plus copies shifted one pixel in each axis direction.
static void drawThickLine(int x1, int y1, int x2, int y2, uint16_t color) {
  display.drawLine(x1, y1, x2, y2, color);
  display.drawLine(x1 - 1, y1, x2 - 1, y2, color);
  display.drawLine(x1 + 1, y1, x2 + 1, y2, color);
  display.drawLine(x1, y1 - 1, x2, y2 - 1, color);
  display.drawLine(x1, y1 + 1, x2, y2 + 1, color);
}

void drawGraph() {
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;
  int graphWidth = SCREEN_WIDTH - 2 * GRAPH_MARGIN;

  // Gridlines sit 8px inside the content region; min and max map onto them.
  int plotTop = graphY + 8;
  int plotBottom = graphY + graphHeight - 8;

  // Clear the whole content region (covers the left strip and drawer leftovers)
  display.fillRect(0, TITLE_HEIGHT + NAV_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT - (TITLE_HEIGHT + NAV_HEIGHT), COLOR_BACKGROUND);

  int dataCount = getDataCount();

  // If no data yet, show waiting message
  if(dataCount == 0) {
    drawText("Waiting for data...", SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2,
             &FreeSans12pt7b, COLOR_MUTED, ALIGN_CENTER);
    return;
  }

  // Get data for current view
  float* data;
  switch(currentView) {
    case VIEW_TEMP:
      data = getTempData();
      break;
    case VIEW_HUMIDITY:
      data = getHumidityData();
      break;
    case VIEW_PRESSURE:
      data = getPressureData();
      break;
  }
  uint16_t lineColor = getViewColor(currentView);
  String unit = getViewUnit(currentView);

  // The graph always shows every buffered sample
  int pointsToPlot = dataCount;

  float xStep = (float)graphWidth / (pointsToPlot - 1);
  if(pointsToPlot == 1) xStep = 0;

  float minValue, maxValue;
  getMinMaxValues(&minValue, &maxValue);
  float valueRange = maxValue - minValue;

  int startIdx = getStartIndex();

  // Point to highlight and read out: the one under the finger, else the newest
  int selected = (scrubIndex >= 0) ? min(scrubIndex, pointsToPlot - 1) : pointsToPlot - 1;

  // Gridlines with min/max labels
  display.fillRect(GRAPH_MARGIN, plotTop - 1, graphWidth, 2, COLOR_GRID);
  display.fillRect(GRAPH_MARGIN, plotBottom - 1, graphWidth, 2, COLOR_GRID);
  drawText(String(convertForCurrentView(currentView, maxValue), 1),
           GRAPH_MARGIN + graphWidth - 6, plotTop - 5, &FreeSans9pt7b, COLOR_MUTED, ALIGN_RIGHT);
  drawText(String(convertForCurrentView(currentView, minValue), 1),
           GRAPH_MARGIN + graphWidth - 6, plotBottom - 5, &FreeSans9pt7b, COLOR_MUTED, ALIGN_RIGHT);

  // Cursor line under the finger (drawn first so the data line sits on top)
  if(scrubIndex >= 0) {
    int cursorX = GRAPH_MARGIN + (int)(selected * xStep);
    display.fillRect(cursorX - 1, plotTop, 2, plotBottom - plotTop, COLOR_MUTED);
  }

  // Draw lines between points
  int lastX = GRAPH_MARGIN;
  int lastY = plotBottom;
  int selX = GRAPH_MARGIN;
  int selY = plotBottom;
  if(valueRange > 0.001 && pointsToPlot > 1) {
    for(int i = 1; i < pointsToPlot; i++) {
      int idx1 = (startIdx + i - 1) % getMaxPoints();
      int idx2 = (startIdx + i) % getMaxPoints();

      int x1 = GRAPH_MARGIN + (i - 1) * xStep;
      int x2 = GRAPH_MARGIN + i * xStep;

      int y1 = plotBottom - ((data[idx1] - minValue) / valueRange * (plotBottom - plotTop));
      int y2 = plotBottom - ((data[idx2] - minValue) / valueRange * (plotBottom - plotTop));

      y1 = constrain(y1, plotTop, plotBottom);
      y2 = constrain(y2, plotTop, plotBottom);

      drawThickLine(x1, y1, x2, y2, lineColor);
      if(i == 1 && selected == 0) { selX = x1; selY = y1; }
      if(i == selected) { selX = x2; selY = y2; }
    }
  } else if(pointsToPlot == 1) {
    int idx = startIdx;
    selY = plotBottom - ((data[idx] - minValue) / (valueRange > 0.001 ? valueRange : 1) * (plotBottom - plotTop));
    selY = constrain(selY, plotTop, plotBottom);
  }

  // Marker on the selected point
  if(valueRange > 0.001 || pointsToPlot == 1) {
    display.fillCircle(selX, selY, 8, COLOR_BACKGROUND);
    display.fillCircle(selX, selY, 5, lineColor);
  }

  // Display the selected reading's value with its unit
  int selectedIdx = (startIdx + selected) % getMaxPoints();
  int valueWidth = drawText(String(convertForCurrentView(currentView, data[selectedIdx]), 1),
                            GRAPH_MARGIN + 14, graphY + 50, &FreeSansBold24pt7b, lineColor);
  drawText(unit, GRAPH_MARGIN + 14 + valueWidth + 4, graphY + 50,
           &FreeSans12pt7b, COLOR_MUTED);
}

void handleTouch() {
  static bool wasTouched = false;
  static unsigned long lastTouchTime = 0;
  static unsigned long lastSingleTouchTime = 0;  // Track single touch timing
  static uint8_t lastContactCount = 0;
  static bool scrubActive = false;
  
  GDTpoint_t points[5];
  uint8_t contacts = touchDetector.getTouchPoints(points);
  
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;
  
  if(contacts >= 2) {
    // Multi-touch has no meaning any more; ignore it.
    lastContactCount = contacts;
    return;
  }

  if(contacts == 1) {
    // Single touch - icon/drawer handling OR scrubbing the graph
    lastSingleTouchTime = millis();

    // Transform coordinates for rotation
    int touchX = points[0].y;
    int touchY = 480 - points[0].x;

    bool onIcon = (touchX >= 0 && touchX < ICON_TAP_WIDTH &&
                   touchY >= 0 && touchY < NAV_HEIGHT);

    if(drawerOpen) {
      // Drawer covers the graph - suppress scrubbing, handle a single discrete tap.
      if(!wasTouched) {
        if(millis() - lastTouchTime < 200) {
          lastContactCount = contacts;
          return;
        }

        wasTouched = true;
        lastTouchTime = millis();

        if(!onIcon) {
          bool inDrawer = (touchX >= 0 && touchX < DRAWER_WIDTH &&
                           touchY >= graphY && touchY < graphY + graphHeight);

          if(inDrawer) {
            int rowHeight = graphHeight / 5;
            int rowIndex = (touchY - graphY) / rowHeight;

            if(rowIndex >= 4) {
              currentScreen = SCREEN_SETTINGS;
              currentView = VIEW_TEMP;
              updateMinMaxForCurrentView();
              Serial.println("Switched to Settings");
            } else if(rowIndex == 0) {
              currentScreen = SCREEN_DASHBOARD;
              Serial.println("Switched to Dashboard");
            } else {
              ViewMode newView = currentView;

              if(rowIndex == 1) newView = VIEW_TEMP;
              else if(rowIndex == 2) newView = VIEW_HUMIDITY;
              else newView = VIEW_PRESSURE;

              currentScreen = SCREEN_GRAPH;
              currentView = newView;
              updateMinMaxForCurrentView();
              Serial.print("Switched to view: ");
              Serial.println(currentView);
            }
          }
        }

        drawerOpen = false;
        drawNavBar();
        setRedrawFlag();
      }

      lastContactCount = contacts;
      return;
    }

    // Check if touch is in the content area (graph or settings screen)
    bool inGraph = (touchY >= graphY && touchY <= graphY + graphHeight);

    if(inGraph && currentScreen == SCREEN_SETTINGS) {
      // Settings screen - hit-test each row's option buttons.
      if(!wasTouched) {
        if(millis() - lastTouchTime < 200) {
          lastContactCount = contacts;
          return;
        }

        wasTouched = true;
        lastTouchTime = millis();

        SettingRow rows[2];
        getSettingRows(rows);

        for(int r = 0; r < 2; r++) {
          int rowTop = graphY + r * SETTINGS_ROW_HEIGHT;
          int buttonY = rowTop + SETTINGS_BUTTON_Y_OFFSET;

          if(touchY < buttonY || touchY >= buttonY + SETTINGS_BUTTON_HEIGHT) {
            continue;
          }

          for(int i = 0; i < rows[r].optionCount; i++) {
            int buttonX = GRAPH_MARGIN + SETTINGS_BUTTON_X_OFFSET +
                          i * (SETTINGS_BUTTON_WIDTH + SETTINGS_BUTTON_GAP);

            if(touchX >= buttonX && touchX < buttonX + SETTINGS_BUTTON_WIDTH) {
              rows[r].onSelect(i);
              setRedrawFlag();
              Serial.print("Settings row ");
              Serial.print(r);
              Serial.print(" set to option ");
              Serial.println(i);
              break;
            }
          }

          break;
        }
      }

      lastContactCount = contacts;
      return;
    }

    if(inGraph && currentScreen == SCREEN_GRAPH) {
      // A touch that began elsewhere (e.g. a drawer row tap whose finger is
      // still down) must not start a scrub.
      if(!scrubActive && wasTouched) {
        lastContactCount = contacts;
        return;
      }

      scrubActive = true;

      int dataCount = getDataCount();
      if(dataCount > 0) {
        int graphWidth = SCREEN_WIDTH - 2 * GRAPH_MARGIN;
        int idx = 0;
        if(dataCount > 1) {
          idx = ((touchX - GRAPH_MARGIN) * (dataCount - 1) + graphWidth / 2) / graphWidth;
          idx = constrain(idx, 0, dataCount - 1);
        }

        if(idx != scrubIndex) {
          scrubIndex = idx;
          setRedrawFlag();
        }
      }

      wasTouched = true;
      lastContactCount = contacts;
      return;
    }
    
    // Not in graph area - check for hamburger icon tap
    if(!wasTouched && !scrubActive) {
      if(millis() - lastTouchTime < 200) {
        lastContactCount = contacts;
        return;
      }

      wasTouched = true;
      lastTouchTime = millis();

      if(onIcon) {
        drawerOpen = true;
        drawNavBar();
        drawDrawer();
        Serial.println("Drawer opened");
      }
    }

    lastContactCount = contacts;
  }
  
  if(contacts == 0) {
    // Finger lifted: once no touch has been seen for SCRUB_RELEASE_MS, go back to the latest reading
    if(scrubActive && millis() - lastSingleTouchTime > SCRUB_RELEASE_MS) {
      scrubActive = false;
      if(scrubIndex >= 0) {
        scrubIndex = -1;
        setRedrawFlag();
      }
    }
    
    if(millis() - lastTouchTime > 150) {
      wasTouched = false;
    }
    
    lastContactCount = 0;
  }
}