#include <ArduinoIoTCloud.h>
#include <Arduino_ConnectionHandler.h>
#include "board_config.h"
#include "secrets.h"

WiFiConnectionHandler ArduinoIoTPreferredConnection(SECRET_WIFI_SSID, SECRET_WIFI_PASS);

float humidity;
float pressure;
float temp;

#if defined(BOARD_MKR_IOT_CARRIER)
int light_red;
int light_green;
int light_blue;
int light_alpha;
#elif defined(BOARD_MKR_ENV_SHIELD)
float illuminance;
float uvIndex;
#endif

void init_cloud_properties() {
  ArduinoCloud.addProperty(humidity, Permission::Read).publishOnChange(0.5f, 5000);
  ArduinoCloud.addProperty(pressure, Permission::Read).publishOnChange(0.5f, 5000);
  ArduinoCloud.addProperty(temp, Permission::Read).publishOnChange(0.5f, 5000);
#if defined(BOARD_MKR_IOT_CARRIER)
  ArduinoCloud.addProperty(light_alpha, Permission::Read).publishOnChange(1, 5000);
#elif defined(BOARD_MKR_ENV_SHIELD)
  ArduinoCloud.addProperty(illuminance, Permission::Read).publishOnChange(1.0f, 5000);
  ArduinoCloud.addProperty(uvIndex, Permission::Read).publishOnChange(0.1f, 5000);
#endif
}
