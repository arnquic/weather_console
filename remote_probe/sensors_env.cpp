#include "board_config.h"

#if defined(BOARD_MKR_ENV_SHIELD)

#include <Arduino_MKRENV.h>

#include "sensors.h"

void initSensors() {
  ENV.begin();
}

void updateSensors() {
  temp = ENV.readTemperature(FAHRENHEIT);
  humidity = ENV.readHumidity();
  pressure = ENV.readPressure();
  illuminance = ENV.readIlluminance();
  uvIndex = ENV.readUVIndex();
}

#endif
