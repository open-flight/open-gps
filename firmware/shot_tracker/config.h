#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Hardware. The board you compile for picks one header from boards/, and this is the
// only place in the firmware that checks which board it is:
//   SparkFun Thing Plus ESP32-S3 (default) - Qwiic OLED, Qwiic Twist, NEO-M9N GPS
//   Adafruit ESP32-S3 Reverse TFT Feather  - built-in TFT and buttons, Ultimate GPS FeatherWing
//
// To add a board, write a header that defines:
//   BOARD_NAME            printed on the serial console at boot
//   BOARD_GPS_DRIVER      header providing GpsReceiver (see gps.h)
//   BOARD_INPUT_DRIVER    header providing Input (see input.h)
//   BOARD_DISPLAY_DRIVER  header providing the Display type (see ui.h)
//   BOARD_POWER_DRIVER    header providing power::begin() and power::sleep() (see power.h)
//   BOARD_GPS_PORT        the Wire/Serial object handed to GpsReceiver::begin()
//   BOARD_GPS_HINT        short hint shown when the GPS isn't detected
//   PIN_SDA, PIN_SCL, I2C_HZ, plus whatever constants its drivers use
// then add it below.
// ---------------------------------------------------------------------------
#if defined(ARDUINO_ADAFRUIT_FEATHER_ESP32S3_REVTFT)
#include "boards/feather_revtft.h"
#else
#include "boards/sparkfun_thing_plus.h"
#endif

#if !defined(BOARD_NAME) || !defined(BOARD_GPS_DRIVER) || !defined(BOARD_INPUT_DRIVER) || \
    !defined(BOARD_DISPLAY_DRIVER) || !defined(BOARD_POWER_DRIVER) || !defined(BOARD_GPS_PORT) || \
    !defined(BOARD_GPS_HINT)
#error "The board header is missing a BOARD_* definition; see the list above"
#endif

// ---------------------------------------------------------------------------
// Battery (MAX17048 fuel gauge)
// ---------------------------------------------------------------------------
constexpr uint32_t FUEL_POLL_MS = 1000;
// Plugging in steps the cell voltage up by charge current x internal resistance
// (typically 50-100 mV) and unplugging steps it back down. A jump this big
// against the recent baseline flips the charging icon immediately.
constexpr float CHG_STEP_V = 0.030f;
// With no step seen for CHG_SETTLE_MS, fall back to the gauge's charge rate
// (%/hr). It's heavily filtered, so it's only trusted once it has settled.
constexpr float CHG_RATE_ON = 1.0f;
constexpr float CHG_RATE_OFF = -1.0f;
constexpr uint32_t CHG_SETTLE_MS = 5UL * 60 * 1000;

// ---------------------------------------------------------------------------
// Round
// ---------------------------------------------------------------------------
constexpr uint8_t NUM_HOLES = 18;
constexpr uint16_t MAX_SHOTS = 250;  // per round; ~36 bytes each

// Club list shown on the dial. Order = dial order. Keep names <= 14 chars.
// The putter must be named exactly PUTTER_NAME (putts record one point, no landing).
#define PUTTER_NAME "Putter"
static const char* const CLUBS[] = {
    "Driver", "3 Wood", "5 Wood", "Hybrid", "4 Iron", "5 Iron", "6 Iron",
    "7 Iron", "8 Iron", "9 Iron", "PW",     "GW",     "SW",     "LW",
    PUTTER_NAME,
};
constexpr uint8_t NUM_CLUBS = sizeof(CLUBS) / sizeof(CLUBS[0]);
// The dial has one extra slot after the clubs: "Hole out" (finishes the hole).
constexpr uint8_t DIAL_HOLE_OUT = NUM_CLUBS;

// ---------------------------------------------------------------------------
// GPS
// ---------------------------------------------------------------------------
constexpr uint8_t GPS_NAV_HZ = 4;                 // solutions per second
constexpr uint32_t GPS_MARK_WINDOW_MS = 2500;     // average fixes for this long when marking a point
constexpr uint8_t GPS_MARK_MIN_SAMPLES = 3;       // below this the mark counts as failed
constexpr uint32_t GPS_MAX_GOOD_HACC_MM = 8000;   // fixes worse than this are ignored while marking

// ---------------------------------------------------------------------------
// UI
// ---------------------------------------------------------------------------
constexpr bool USE_YARDS = true;             // false = metres
constexpr uint32_t LONG_PRESS_MS = 700;      // hold the dial this long to open the menu
constexpr uint32_t RESULT_SHOW_MS = 4000;    // how long the "152 yds" result stays up
constexpr uint32_t UI_REFRESH_MS = 250;
