#include "ui.h"
#include <lvgl.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>

static const struct device *display_dev =
    DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

// ---------------------------
// ---- UI Thread Defines ----
// ---------------------------

#define UI_THREAD_STACK_SIZE 4096 // lvgl needs a decent amount of stack!
#define UI_THREAD_PRIORITY 5
K_KERNEL_STACK_DEFINE(ui_thread_stack, UI_THREAD_STACK_SIZE);

void ui_thread_fn(void *arg1, void *arg2, void *arg3);
static struct k_thread ui_thread;

#define SLEEP_TIME_MS 5

// ----------------------------------
// ---- UI Message Queue Defines ----
// ----------------------------------

K_MSGQ_DEFINE(ui_msgq, sizeof(enum ui_event), 5, 1);

// --------------------------
// ---- Context Defines -----
// --------------------------

static struct {
  struct screen *active_screen;
} ui_ctx;

/*
  Helpers
*/

void ui_thread_fn(void *arg1, void *arg2, void *arg3) {
  ARG_UNUSED(arg1);
  ARG_UNUSED(arg2);
  ARG_UNUSED(arg3);

  ui_ctx.active_screen = &home_scr;
  ui_ctx.active_screen->enter();

  enum ui_event ev;
  struct screen *next;
  while (1) {
    // lvgl screen update
    lv_timer_handler();

    if (k_msgq_get(&ui_msgq, &ev, K_NO_WAIT) == 0) {
      printk("ev num: %d\n", ev);
      // note: skipping the lvgl lock for now since any ui updates
      // are currently handled with native lvgl callbacks
      next = ui_ctx.active_screen->on_event(ev);
      if (next) {
        // lock required when destroying and creating lvgl elements
        // as part of switching screens
        lv_lock();
        ui_ctx.active_screen->exit();
        ui_ctx.active_screen = next;
        ui_ctx.active_screen->enter();
        lv_unlock();
      }
    }
    k_msleep(SLEEP_TIME_MS);
  }
}

/*
  Public API
*/

int ui_init(void) {
  if (!device_is_ready(display_dev)) {
    return -ENODEV;
  }

  display_blanking_off(display_dev);

  k_thread_create(&ui_thread, ui_thread_stack, UI_THREAD_STACK_SIZE,
                  &ui_thread_fn, NULL, NULL, NULL, UI_THREAD_PRIORITY, 0,
                  K_NO_WAIT);

  return 0;
}

int ui_notify(enum ui_event ev) { return k_msgq_put(&ui_msgq, &ev, K_NO_WAIT); }
