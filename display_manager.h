#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include "Arduino_GigaDisplay_GFX.h"
#include "Arduino_GigaDisplayTouch.h"

// Layout constants
#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 480
#define TITLE_HEIGHT 0       // Removed title bar
#define NAV_HEIGHT 50
#define GRAPH_MARGIN 20

// Hamburger icon
#define ICON_MARGIN 10
#define ICON_SIZE 30
#define ICON_BAR_HEIGHT 4
#define ICON_BAR_GAP 4
#define ICON_Y 15
#define ICON_TAP_WIDTH 60

// Drawer
#define DRAWER_WIDTH 220
#define GEAR_ICON_RADIUS 10

// Settings screen
#define SETTINGS_BUTTON_WIDTH 150
#define SETTINGS_BUTTON_HEIGHT 50
#define SETTINGS_BUTTON_GAP 20
#define SETTINGS_BUTTON_Y_OFFSET 60
#define SETTINGS_BUTTON_X_OFFSET 20
#define SETTINGS_ROW_HEIGHT 120

// Dashboard screen
#define DASHBOARD_CARD_GAP 20

// Colors (RGB565)
#define COLOR_BACKGROUND 0x10A3        // #10151C
#define COLOR_SURFACE 0x1905           // #1A212B
#define COLOR_SURFACE_ACTIVE 0x2167    // #252E3B
#define COLOR_GRID 0x2146              // #222B36
#define COLOR_TEXT 0xE75E              // #E6EAF0
#define COLOR_MUTED 0x8CB4             // #8A94A3
#define COLOR_TEMP_LINE 0xFBCC         // #FF7A66
#define COLOR_HUMIDITY_LINE 0x3E96     // #3FD0B5
#define COLOR_PRESSURE_LINE 0x6D5F     // #6CA8FF
#define COLOR_PILL_ACTIVE 0x6D5F       // selected pill / active Dashboard+Settings accent

// Legacy colors, removed once every screen is migrated
#define COLOR_TITLE_BG 0x001F
#define COLOR_NAV_BG 0x4208
#define COLOR_BUTTON_BG 0x528A
#define COLOR_BUTTON_ACTIVE 0x001F
#define COLOR_NAV_ACTIVE 0xFFE0

// View modes
enum ViewMode { VIEW_TEMP, VIEW_HUMIDITY, VIEW_PRESSURE };

// Screens
enum ScreenMode { SCREEN_GRAPH, SCREEN_SETTINGS, SCREEN_DASHBOARD };

// Function declarations
void initDisplay();
void drawStaticElements();
void drawNavBar();
void drawHamburgerIcon();
void drawCloseIcon();
void drawDrawer();
void drawSettingsScreen();
void drawDashboardScreen();
void drawGraph();
void handleTouch();
ViewMode getCurrentView();
void setCurrentView(ViewMode view);
ScreenMode getCurrentScreen();
bool needsRedraw();
void clearRedrawFlag();
void setRedrawFlag();

#endif