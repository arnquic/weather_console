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

// Touch gesture state
static bool gestureActive = false;
static int initialDistance = 0;
static int initialZoomLevel = 0;
static int initialPanX = 0;
static int initialOffset = 0;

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

  // Zoom count, only while zoomed in
  int dataCount = getDataCount();
  int zoomLevel = getZoomLevel();
  if(dataCount > 0 && zoomLevel < dataCount) {
    drawText(String(min(zoomLevel, dataCount)) + "/" + String(dataCount),
             SCREEN_WIDTH - 20, baseline, &FreeSans9pt7b, COLOR_MUTED, ALIGN_RIGHT);
  }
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

static void applyScrollMode(uint8_t i)   { setScrollMode((ScrollMode)i); }
static void applyTempUnit(uint8_t i)     { setTemperatureUnit((TemperatureUnit)i); }
static void applyPressureUnit(uint8_t i) { setPressureUnit((PressureUnit)i); }

static void getSettingRows(SettingRow rows[3]) {
  static const char* scrollOpts[]   = {"Natural", "Classic"};
  static const char* tempOpts[]     = {"F", "C"};
  static const char* pressureOpts[] = {"hPa", "mmHg", "psi"};

  rows[0] = { "Scroll Style",     scrollOpts,   2, (uint8_t)getScrollMode(),      applyScrollMode };
  rows[1] = { "Temperature Unit", tempOpts,     2, (uint8_t)getTemperatureUnit(), applyTempUnit };
  rows[2] = { "Pressure Unit",    pressureOpts, 3, (uint8_t)getPressureUnit(),    applyPressureUnit };
}

void drawSettingsScreen() {
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;
  int graphWidth = SCREEN_WIDTH - 2 * GRAPH_MARGIN;

  // Clear settings area, including the margin strip to the left of the
  // frame (the drawer paints all the way to x=0, wider than GRAPH_MARGIN).
  display.fillRect(0, graphY, GRAPH_MARGIN, graphHeight, COLOR_BACKGROUND);
  display.fillRect(GRAPH_MARGIN + 1, graphY + 1,
                   graphWidth - 2, graphHeight - 2, COLOR_BACKGROUND);

  SettingRow rows[3];
  getSettingRows(rows);

  for(int r = 0; r < 3; r++) {
    int rowTop = graphY + r * SETTINGS_ROW_HEIGHT;

    display.setTextSize(2);
    display.setTextColor(COLOR_TEXT);
    display.setCursor(GRAPH_MARGIN + 20, rowTop + 20);
    display.print(rows[r].label);

    int buttonY = rowTop + SETTINGS_BUTTON_Y_OFFSET;

    for(int i = 0; i < rows[r].optionCount; i++) {
      int buttonX = GRAPH_MARGIN + SETTINGS_BUTTON_X_OFFSET +
                    i * (SETTINGS_BUTTON_WIDTH + SETTINGS_BUTTON_GAP);
      bool active = (i == rows[r].currentIndex);

      display.fillRoundRect(buttonX, buttonY, SETTINGS_BUTTON_WIDTH, SETTINGS_BUTTON_HEIGHT, 8,
                             active ? COLOR_BUTTON_ACTIVE : COLOR_BUTTON_BG);
      display.drawRoundRect(buttonX, buttonY, SETTINGS_BUTTON_WIDTH, SETTINGS_BUTTON_HEIGHT, 8,
                             active ? COLOR_NAV_ACTIVE : COLOR_TEXT);

      display.setTextSize(2);
      display.setTextColor(active ? COLOR_NAV_ACTIVE : COLOR_TEXT);
      display.setCursor(buttonX + 20, buttonY + 17);
      display.print(rows[r].options[i]);
    }
  }

  // Restore frame border in case anything touched the edge pixels
  display.drawRect(GRAPH_MARGIN, graphY, graphWidth, graphHeight, COLOR_TEXT);
}

void drawDashboardScreen() {
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;
  int graphWidth = SCREEN_WIDTH - 2 * GRAPH_MARGIN;

  // Clear dashboard area, including the margin strip to the left of the
  // frame (the drawer paints all the way to x=0, wider than GRAPH_MARGIN).
  display.fillRect(0, graphY, GRAPH_MARGIN, graphHeight, COLOR_BACKGROUND);
  display.fillRect(GRAPH_MARGIN + 1, graphY + 1,
                   graphWidth - 2, graphHeight - 2, COLOR_BACKGROUND);

  if(getDataCount() == 0) {
    display.setTextSize(2);
    display.setTextColor(COLOR_TEXT);
    display.setCursor(SCREEN_WIDTH / 2 - 100, SCREEN_HEIGHT / 2);
    display.print("Waiting for data...");
    display.drawRect(GRAPH_MARGIN, graphY, graphWidth, graphHeight, COLOR_TEXT);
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

    display.drawRoundRect(cardX, cardTop, cardWidth, cardHeight, 8, accentColor);

    display.setTextSize(2);
    display.setTextColor(COLOR_TEXT);
    display.setCursor(cardX + 20, cardTop + 20);
    display.print(getViewLabel(views[i]));

    String valueText = String(convertForCurrentView(views[i], rawAverages[i]), 1) +
                        " " + getViewUnit(views[i]);

    display.setTextSize(3);
    display.setTextColor(accentColor);
    int textX = cardX + (cardWidth - (int)valueText.length() * 18) / 2;
    if(textX < cardX + 10) textX = cardX + 10;
    display.setCursor(textX, cardTop + cardHeight / 2);
    display.print(valueText);
  }

  // Restore frame border in case anything touched the edge pixels
  display.drawRect(GRAPH_MARGIN, graphY, graphWidth, graphHeight, COLOR_TEXT);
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
  display.fillRect(0, graphY, SCREEN_WIDTH, graphHeight, COLOR_BACKGROUND);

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

  // Use zoom level instead of all data
  int zoomLevel = getZoomLevel();
  int viewOffset = getViewOffset();
  int pointsToPlot = min(zoomLevel, dataCount);

  float xStep = (float)graphWidth / (pointsToPlot - 1);
  if(pointsToPlot == 1) xStep = 0;

  float minValue, maxValue;
  getMinMaxValues(&minValue, &maxValue);
  float valueRange = maxValue - minValue;

  // Calculate starting index based on zoom and offset
  int startIdx;
  if(dataCount <= getMaxPoints()) {
    startIdx = max(0, dataCount - zoomLevel - viewOffset);
  } else {
    int currentIndex = getCurrentIndex();
    startIdx = (currentIndex - zoomLevel - viewOffset + getMaxPoints()) % getMaxPoints();
  }

  // Gridlines with min/max labels
  display.fillRect(GRAPH_MARGIN, plotTop - 1, graphWidth, 2, COLOR_GRID);
  display.fillRect(GRAPH_MARGIN, plotBottom - 1, graphWidth, 2, COLOR_GRID);
  drawText(String(convertForCurrentView(currentView, maxValue), 1),
           GRAPH_MARGIN + graphWidth - 6, plotTop - 5, &FreeSans9pt7b, COLOR_MUTED, ALIGN_RIGHT);
  drawText(String(convertForCurrentView(currentView, minValue), 1),
           GRAPH_MARGIN + graphWidth - 6, plotBottom - 5, &FreeSans9pt7b, COLOR_MUTED, ALIGN_RIGHT);

  // Draw lines between points
  int lastX = GRAPH_MARGIN;
  int lastY = plotBottom;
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
      lastX = x2;
      lastY = y2;
    }
  } else if(pointsToPlot == 1) {
    int idx = startIdx;
    lastY = plotBottom - ((data[idx] - minValue) / (valueRange > 0.001 ? valueRange : 1) * (plotBottom - plotTop));
    lastY = constrain(lastY, plotTop, plotBottom);
  }

  // Marker on the latest visible point
  if(valueRange > 0.001 || pointsToPlot == 1) {
    display.fillCircle(lastX, lastY, 8, COLOR_BACKGROUND);
    display.fillCircle(lastX, lastY, 5, lineColor);
  }

  // Display current value (rightmost visible point) with its unit
  int latestIdx = (startIdx + pointsToPlot - 1) % getMaxPoints();
  int valueWidth = drawText(String(convertForCurrentView(currentView, data[latestIdx]), 1),
                            GRAPH_MARGIN + 14, graphY + 50, &FreeSansBold24pt7b, lineColor);
  drawText(unit, GRAPH_MARGIN + 14 + valueWidth + 4, graphY + 50,
           &FreeSans12pt7b, COLOR_MUTED);
}

int calculateDistance(int x1, int y1, int x2, int y2) {
  int dx = x2 - x1;
  int dy = y2 - y1;
  return sqrt(dx * dx + dy * dy);
}

void handleTouch() {
  static bool wasTouched = false;
  static unsigned long lastTouchTime = 0;
  static unsigned long lastMultiTouchTime = 0;
  static unsigned long lastSingleTouchTime = 0;  // Track single touch timing
  static uint8_t lastContactCount = 0;
  static int panStartX = 0;
  static int panStartOffset = 0;
  static bool panActive = false;
  
  GDTpoint_t points[5];
  uint8_t contacts = touchDetector.getTouchPoints(points);
  
  int graphY = TITLE_HEIGHT + NAV_HEIGHT + GRAPH_MARGIN;
  int graphHeight = SCREEN_HEIGHT - graphY - GRAPH_MARGIN;
  
  if(contacts >= 2) {
    if(drawerOpen || currentScreen != SCREEN_GRAPH) {
      // Pinch/zoom is suppressed while the drawer covers the graph,
      // or while a non-graph screen (e.g. Settings) is showing.
      lastContactCount = contacts;
      return;
    }

    // Two finger gesture - pinch to zoom only
    lastMultiTouchTime = millis();
    panActive = false;  // Disable pan when doing two-finger gesture
    
    // Transform both touch points
    int touch1X = points[0].y;
    int touch1Y = 480 - points[0].x;
    int touch2X = points[1].y;
    int touch2Y = 480 - points[1].x;
    
    // Check if both touches are in graph area
    bool inGraph = (touch1Y >= graphY && touch1Y <= graphY + graphHeight &&
                    touch2Y >= graphY && touch2Y <= graphY + graphHeight);
    
    if(inGraph) {
      int currentDistance = calculateDistance(touch1X, touch1Y, touch2X, touch2Y);
      
      if(!gestureActive) {
        // Start of gesture
        gestureActive = true;
        initialDistance = currentDistance;
        initialZoomLevel = getZoomLevel();
        
        Serial.print("Zoom gesture started - Initial distance: ");
        Serial.print(initialDistance);
        Serial.print(", Zoom level: ");
        Serial.println(initialZoomLevel);
      } else {
        // Continue existing gesture
        int absDistanceChange = abs(currentDistance - initialDistance);
        
        if(absDistanceChange > 5) {
          Serial.print("Distance change: ");
          Serial.println(absDistanceChange);
        }
        
        // Zoom when there's significant distance change
        if(absDistanceChange > 30) {
          float zoomFactor = (float)initialDistance / currentDistance;
          int newZoom = initialZoomLevel * zoomFactor;
          setZoomLevel(newZoom);
          drawNavBar();

          Serial.print("Zooming - Factor: ");
          Serial.print(zoomFactor);
          Serial.print(", New zoom: ");
          Serial.println(getZoomLevel());
        }
      }
      
      wasTouched = true;
    }
    
    lastContactCount = contacts;
    return;
  }
  
  if(contacts == 1) {
    // Single touch - icon/drawer handling OR pan
    lastSingleTouchTime = millis();  // Update single touch time

    // Only handle if gesture has timed out
    if(gestureActive && millis() - lastMultiTouchTime < 150) {
      lastContactCount = contacts;
      return;
    }

    // Transform coordinates for rotation
    int touchX = points[0].y;
    int touchY = 480 - points[0].x;

    bool onIcon = (touchX >= 0 && touchX < ICON_TAP_WIDTH &&
                   touchY >= 0 && touchY < NAV_HEIGHT);

    if(drawerOpen) {
      // Drawer covers the graph - suppress pan, handle a single discrete tap.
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

        SettingRow rows[3];
        getSettingRows(rows);

        for(int r = 0; r < 3; r++) {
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
      // Panning in graph area
      if(!panActive) {
        // Start pan
        panActive = true;
        panStartX = touchX;
        panStartOffset = getViewOffset();
        
        Serial.print("Pan started at x: ");
        Serial.print(touchX);
        Serial.print(", offset: ");
        Serial.println(panStartOffset);
      } else {
        // Continue pan
        int panChange = touchX - panStartX;
        int absPanChange = abs(panChange);
        
        if(absPanChange > 5) {
          // Pan left/right - direction depends on the scroll mode setting
          int panDelta = (getScrollMode() == SCROLL_NATURAL) ? (panChange / 3) : (-panChange / 3);
          int newOffset = panStartOffset + panDelta;
          setViewOffset(newOffset);
          drawNavBar();

          if(absPanChange > 10) {  // Only log significant movement
            Serial.print("Panning - Change: ");
            Serial.print(panChange);
            Serial.print(", Delta: ");
            Serial.print(panDelta);
            Serial.print(", New offset: ");
            Serial.print(getViewOffset());
            Serial.print(" / ");
            Serial.println(getMaxViewOffset());
          }
        }
      }
      
      wasTouched = true;
      lastContactCount = contacts;
      return;
    }
    
    // Not in graph area - check for hamburger icon tap
    if(!wasTouched && !panActive) {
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
    // Only end gesture if we haven't seen multi-touch for 150ms
    if(gestureActive && millis() - lastMultiTouchTime > 150) {
      Serial.println("Zoom gesture ended");
      gestureActive = false;
    }
    
    // Only end pan if we haven't seen single touch for 150ms
    if(panActive && millis() - lastSingleTouchTime > 150) {
      Serial.println("Pan ended");
      panActive = false;
    }
    
    if(millis() - lastTouchTime > 150) {
      wasTouched = false;
    }
    
    lastContactCount = 0;
  }
}