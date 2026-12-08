#pragma once

enum led_mode {
  LED_MODE_OFF,
  LED_MODE_PHASE_EFFECT,
  LED_MODE_WHITE,
  LED_MODE_RED,
  NUM_LED_MODES
};

int ledstrip_init(void);

// ledstrip_set_mode kicks off an async task
int ledstrip_set_mode(enum led_mode mode);
