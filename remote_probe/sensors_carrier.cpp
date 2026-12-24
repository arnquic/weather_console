#include "board_config.h"

#if defined(BOARD_MKR_IOT_CARRIER)

#include "carrier_hardware.h"
#include "sensors.h"

MKRIoTCarrier carrier;

void initSensors() {
  carrier.noCase();
  carrier.begin();
}

void updateSensors() {
  while (!carrier.Light.colorAvailable()) {
    delay(5);
  }

  carrier.Light.readColor(light_red, light_green, light_blue, light_alpha);

  temp = carrier.Env.readTemperature(FAHRENHEIT);
  humidity = carrier.Env.readHumidity();
  pressure = carrier.Pressure.readPressure();
}

#endif
