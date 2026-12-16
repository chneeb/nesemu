// Minimal stand-ins for the few Arduino-core calls the emulator used,
// so it builds as a plain ESP-IDF project.
#pragma once
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_timer.h"
#include "rom/ets_sys.h"

#ifndef INPUT_PULLUP
#define INPUT          GPIO_MODE_INPUT
#define INPUT_PULLUP   0x100
#define OUTPUT         GPIO_MODE_OUTPUT
#define HIGH 1
#define LOW  0
#endif

static inline uint32_t micros(void) { return (uint32_t)esp_timer_get_time(); }
static inline uint32_t millis(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
static inline void delayMicroseconds(uint32_t us) { if (us) esp_rom_delay_us(us); }

static inline void pinMode(int pin, int mode)
{
  gpio_reset_pin((gpio_num_t)pin);
  if (mode == INPUT_PULLUP) {
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLUP_ONLY);
  } else {
    gpio_set_direction((gpio_num_t)pin, (gpio_mode_t)mode);
  }
}
static inline int digitalRead(int pin) { return gpio_get_level((gpio_num_t)pin); }
static inline void digitalWrite(int pin, int level) { gpio_set_level((gpio_num_t)pin, level); }
