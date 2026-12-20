#include "board_config.h"
#include "sensors.h"
#include "output.h"
#include "cloud_properties.h"

void setup() {
  Serial.begin(9600);
#if defined(BOARD_MKR_IOT_CARRIER)
  while (!Serial) {}
#endif

  setDebugMessageLevel(DBG_INFO);
  init_cloud_properties();

  ArduinoCloud.begin(ArduinoIoTPreferredConnection);
  ArduinoCloud.printDebugInfo();
  while (!ArduinoCloud.connected()) {
    ArduinoCloud.update();
    delay(500);
  }

  initSensors();
  initOutput();
}

void loop() {
  ArduinoCloud.update();
  updateSensors();
  updateOutput();
}
