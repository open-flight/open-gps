#pragma once
#include <Arduino.h>
// SparkFun Thing Plus ESP32-S3 + NEO-M9N GPS, Qwiic OLED 1.3" and Qwiic Twist, all on the
// Qwiic rail. Pins are from SparkFun's KiCad netlist. Selected by config.h; see there for what
// every board header must define.

#define BOARD_NAME "SparkFun Thing Plus ESP32-S3"

// Driver headers for this board's hardware
#define BOARD_GPS_DRIVER "gps_ublox.h"
#define BOARD_INPUT_DRIVER "input_twist.h"
#define BOARD_DISPLAY_DRIVER "display_oled.h"
#define BOARD_POWER_DRIVER "power_sparkfun.h"
#define BOARD_GPS_PORT Wire  // the bus Gps::begin() hands the GPS driver
#define BOARD_GPS_HINT "check Qwiic cable"  // shown when the GPS isn't detected

constexpr int PIN_QWIIC_EN = 45;  // drives the RT9080 that powers the Qwiic rail (GPS, OLED, Twist)
constexpr int PIN_SDA = 8;
constexpr int PIN_SCL = 9;
constexpr uint32_t I2C_HZ = 400000;
