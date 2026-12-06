#pragma once
#include <Arduino.h>
// Adafruit ESP32-S3 Reverse TFT Feather + Ultimate GPS FeatherWing. The built-in TFT and the
// D0-D2 buttons replace the OLED and Twist. TFT and NeoPixel pins come from the board variant.
// Selected by config.h; see there for what every board header must define.

#define BOARD_NAME "Adafruit ESP32-S3 Reverse TFT Feather"

// Driver headers for this board's hardware
#define BOARD_GPS_DRIVER "gps_mtk.h"
#define BOARD_INPUT_DRIVER "input_buttons.h"
#define BOARD_DISPLAY_DRIVER "display_tft.h"
#define BOARD_POWER_DRIVER "power_feather.h"
#define BOARD_GPS_PORT Serial1  // the UART Gps::begin() hands the GPS driver
#define BOARD_GPS_HINT "check GPS wing"  // shown when the GPS isn't detected

constexpr int PIN_SDA = SDA;  // STEMMA QT; also the MAX17048 fuel gauge
constexpr int PIN_SCL = SCL;
constexpr uint32_t I2C_HZ = 400000;

// GPS
constexpr int PIN_GPS_RX = RX;  // Ultimate GPS FeatherWing TX -> Feather RX
constexpr int PIN_GPS_TX = TX;
constexpr uint32_t GPS_BAUD = 57600;  // switched up from the module's 9600 default at boot
constexpr float GPS_HDOP_UERE_MM = 3000;  // NMEA has no accuracy field: estimate = HDOP x this (~3 m CEP spec)

// Buttons stand in for the dial: up/down turn it, select clicks it, holding select opens the menu.
// If up and down feel backwards on your board, swap these two.
constexpr int PIN_BTN_UP = 0;      // D0, active LOW (also BOOT)
constexpr int PIN_BTN_SELECT = 1;  // D1, active HIGH
constexpr int PIN_BTN_DOWN = 2;    // D2, active HIGH
constexpr uint32_t BUTTON_REPEAT_DELAY_MS = 400;  // hold up/down this long to auto-repeat
constexpr uint32_t BUTTON_REPEAT_MS = 120;

// TFT
constexpr uint8_t TFT_ROTATION = 3;  // 1 turns the screen upside down
constexpr uint16_t TFT_FG = 0xFFFF;  // RGB565 white
constexpr uint16_t TFT_BG = 0x0000;  // black
