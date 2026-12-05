#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "config.h"

struct InputEvents {
  int16_t turn = 0;      // detents since last poll (+ clockwise)
  bool click = false;    // short press, fired on release
  bool longPress = false;// fired once when held past LONG_PRESS_MS
  bool any() const { return turn || click || longPress; }
};

// Input polls the board's controls: begin(wire), present(), poll() returns InputEvents,
// lastActivity(), and setColor() for the status LED. The board header names the driver.
#include BOARD_INPUT_DRIVER
