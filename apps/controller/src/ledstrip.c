#include "ledstrip.h"
#include <zephyr/drivers/gpio.h>

#define LED_STRIP_ENABLE_PULSE_WAIT_MS 50
#define LED_STRIP_MODE_PULSE_WAIT_MS 100

static struct gpio_dt_spec ledstrip_enable_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(ledstripctrl), enable_gpios);
static struct gpio_dt_spec ledstrip_mode_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(ledstripctrl), mode_gpios);

static struct {
  struct gpio_dt_spec *en_pin;
  struct gpio_dt_spec *mode_pin;
  bool initialized;
} io;

static enum led_mode curr_mode; // only touched by work fn
static atomic_t target_mode = ATOMIC_INIT(LED_MODE_OFF); // thread safe

static uint8_t num_pulses[NUM_LED_MODES] = {[LED_MODE_OFF] = 0,
                                            [LED_MODE_PHASE_EFFECT] = 9,
                                            [LED_MODE_WHITE] = 7,
                                            [LED_MODE_RED] = 1};

#define LEDSTRIP_STACK_SIZE 1024
#define LEDSTRIP_PRIORITY 10

K_KERNEL_STACK_DEFINE(ledstrip_stack_area, LEDSTRIP_STACK_SIZE);

static struct k_work_q ledstrip_work_q;
static void ledstrip_work_fn(struct k_work *w);

K_WORK_DEFINE(ledstrip_work, ledstrip_work_fn);

/*
  Helpers
*/
static void ledstrip_work_fn(struct k_work *w) {
  enum led_mode target = atomic_get(&target_mode);

  if (target == curr_mode) {
    return;
  }

  // reset the module
  gpio_pin_set_dt(io.mode_pin, 0);
  gpio_pin_set_dt(io.en_pin, 0);
  k_msleep(LED_STRIP_ENABLE_PULSE_WAIT_MS);
  gpio_pin_set_dt(io.en_pin, 1);
  k_msleep(LED_STRIP_ENABLE_PULSE_WAIT_MS);

  uint8_t pulse_count = num_pulses[target];
  while (pulse_count > 0) {
    if (atomic_get(&target_mode) != target) {
      // another mode has been requested now,
      // abort current sequence to allow the next job to run
      curr_mode = -1;
      return;
    }
    gpio_pin_set_dt(io.mode_pin, 1);
    k_msleep(LED_STRIP_MODE_PULSE_WAIT_MS);
    gpio_pin_set_dt(io.mode_pin, 0);
    k_msleep(LED_STRIP_MODE_PULSE_WAIT_MS);
    pulse_count--;
  }

  curr_mode = target;
}

/*
  Public API
*/

int ledstrip_init(void) {
  curr_mode = LED_MODE_OFF;

  io.en_pin = &ledstrip_enable_pin;
  io.mode_pin = &ledstrip_mode_pin;

  if (!gpio_is_ready_dt(io.en_pin)) {
    return -ENODEV;
  }
  if (!gpio_is_ready_dt(io.mode_pin)) {
    return -ENODEV;
  }
  gpio_pin_configure_dt(io.en_pin, GPIO_OUTPUT);
  gpio_pin_configure_dt(io.mode_pin, GPIO_OUTPUT);

  k_work_queue_init(&ledstrip_work_q);
  k_work_queue_start(&ledstrip_work_q, ledstrip_stack_area, LEDSTRIP_STACK_SIZE,
                     LEDSTRIP_PRIORITY, NULL);

  io.initialized = true;

  return 0;
}

int ledstrip_set_mode(enum led_mode mode) {
  if (!io.initialized) {
    return -ENODEV;
  }
  atomic_set(&target_mode, mode);
  return k_work_submit_to_queue(&ledstrip_work_q, &ledstrip_work);
}
