#include "board_config.h"

#if defined(BOARD_MKR_ENV_SHIELD)

#include <Arduino.h>

#include "output.h"
#include "sensors.h"

namespace {
const unsigned long REPORT_INTERVAL_MS = 5000;
unsigned long lastReportMillis = 0;
}  // namespace

void initOutput() {
}

void updateOutput() {
  if (!Serial) return;

  unsigned long now = millis();
  if (now - lastReportMillis < REPORT_INTERVAL_MS) return;
  lastReportMillis = now;

  Serial.print("Temp: ");
  Serial.print(temp);
  Serial.print(" F  Humidity: ");
  Serial.print(humidity);
  Serial.print(" %  Pressure: ");
  Serial.print(pressure);
  Serial.print("  Illuminance: ");
  Serial.print(illuminance);
  Serial.print("  UV Index: ");
  Serial.println(uvIndex);
}

#endif
