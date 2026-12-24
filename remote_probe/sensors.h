#pragma once
#include "board_config.h"

extern float temp;
extern float humidity;
extern float pressure;

#if defined(BOARD_MKR_IOT_CARRIER)
extern int light_red;
extern int light_green;
extern int light_blue;
extern int light_alpha;
#elif defined(BOARD_MKR_ENV_SHIELD)
extern float illuminance;
extern float uvIndex;
#endif

void initSensors();
void updateSensors();
