#pragma once
// Uncomment exactly one, then recompile and upload to that device.
#define BOARD_MKR_IOT_CARRIER
// #define BOARD_MKR_ENV_SHIELD

#if defined(BOARD_MKR_IOT_CARRIER) && defined(BOARD_MKR_ENV_SHIELD)
#error "Only one board may be defined in board_config.h"
#endif
#if !defined(BOARD_MKR_IOT_CARRIER) && !defined(BOARD_MKR_ENV_SHIELD)
#error "Define a board in board_config.h before building"
#endif
