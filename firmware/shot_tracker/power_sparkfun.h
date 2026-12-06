#pragma once
#include <Arduino.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include "config.h"

// Thing Plus Qwiic rail and deep sleep (interface in power.h).
namespace power {

inline void begin() {
  gpio_hold_dis((gpio_num_t)PIN_QWIIC_EN);
  gpio_deep_sleep_hold_dis();
  pinMode(PIN_QWIIC_EN, OUTPUT);
  digitalWrite(PIN_QWIIC_EN, HIGH);
  delay(150);
}

[[noreturn]] inline void sleep() {
  // Cut the Qwiic rail (GPS, OLED, Twist) and hold it low through deep sleep.
  // Tip: cut jumper JP2 on the Thing Plus so the rail defaults OFF and this
  // pin isn't fighting its 10k pull-up (~330 uA) all night.
  digitalWrite(PIN_QWIIC_EN, LOW);
  gpio_hold_en((gpio_num_t)PIN_QWIIC_EN);
  gpio_deep_sleep_hold_en();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);  // only RESET (or the EN switch) wakes us
  esp_deep_sleep_start();
  while (true) {}
}

}  // namespace power
