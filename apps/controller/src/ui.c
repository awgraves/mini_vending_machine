#include "ui.h"
#include "fault.h"
#include <lvgl.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>

static const struct device *display_dev =
    DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

// ---------------------------
// ---- UI Thread Defines ----
// ---------------------------

#define UI_THREAD_STACK_SIZE (16 * 1024) // lvgl needs a decent amount of stack!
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

// ----------------------
// ---- Fault Dialog ----
// ----------------------

static lv_obj_t *fault_dialog_box;

static void close_btn_handler(lv_event_t *e) {
  fault_clear();
  lv_msgbox_close(fault_dialog_box);
}

static void render_fault_dialog(void) {
  const struct fault *f = fault_get();
  if (!f) {
    return;
  }

  fault_dialog_box =
      lv_msgbox_create(NULL); // top level element above any screen
  lv_obj_set_style_text_font(fault_dialog_box, &lv_font_montserrat_16, 0);

  lv_msgbox_add_title(fault_dialog_box, "Whoops!");
  // lv_obj_set_style_text_font(closebtn, &lv_font_montserrat_16, 0);

  lv_msgbox_add_text_fmt(fault_dialog_box, "%s\n\n%s", f->description, f->hint);

  // TODO: coniditionally render buttons based on severity

  lv_obj_t *close_btn = lv_msgbox_add_footer_button(fault_dialog_box, "Okay");
  lv_obj_add_event_cb(close_btn, close_btn_handler, LV_EVENT_CLICKED, NULL);

  // lv_obj_t *closebtn = lv_msgbox_add_close_button(fault_dialog_box);
}

// -------------------
// ---- UI Thread ----
// -------------------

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
      // fault dialog relies on global fault data
      // no screen needs to process separately.
      if (ev == UI_EV_FAULT) {
        render_fault_dialog();
      } else {
        next = ui_ctx.active_screen->on_event(ev);
        if (next) {
          // locking probably not required
          // since all updates are happening sequentially in this single
          // UI thread
          // lv_lock();
          ui_ctx.active_screen->exit();
          ui_ctx.active_screen = next;
          ui_ctx.active_screen->enter();
          // lv_unlock();
        }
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
