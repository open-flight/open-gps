#pragma once
#include "config.h"

// Peripheral power rails and deep sleep. power::begin() turns the rails on at boot (they may still
// be held off from the last power-off); power::sleep() cuts them and never returns. Only RESET
// (or the EN switch) wakes the board. The board header names the driver.
#include BOARD_POWER_DRIVER
