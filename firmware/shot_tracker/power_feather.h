#pragma once
#include <Arduino.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include "config.h"

// Reverse TFT Feather rails and deep sleep (interface in power.h).
namespace power {

// TFT_I2C_POWER feeds both the TFT and the STEMMA QT port. The GPS FeatherWing runs off the 3V
// rail, which stays up, so the app puts it in standby before calling sleep().
static const int RAILS[] = {TFT_I2C_POWER, NEOPIXEL_POWER, TFT_BACKLITE};

inline void begin() {
  gpio_deep_sleep_hold_dis();
  for (int pin : RAILS) {
    gpio_hold_dis((gpio_num_t)pin);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  delay(150);
}

[[noreturn]] inline void sleep() {
  for (int pin : RAILS) {
    digitalWrite(pin, LOW);
    gpio_hold_en((gpio_num_t)pin);
  }
  gpio_deep_sleep_hold_en();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_deep_sleep_start();
  while (true) {}
}

}  // namespace power
