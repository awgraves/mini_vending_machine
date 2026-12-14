#include "ui.h"
#include "fault.h"
#include "misc/lv_palette.h"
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

static void dialog_retry_btn_handler(lv_event_t *e) {
  ui_notify(UI_EV_RETRY_REQUESTED);
  // Note that the screen logic will need to clear the fault
  // after it decides what to do with it.
  lv_msgbox_close(fault_dialog_box);
}

static void dialog_cancel_btn_handler(lv_event_t *e) {
  ui_notify(UI_EV_CANCEL_REQUESTED);
  // Note that the screen logic will need to clear the fault
  // after it decides what to do with it.
  lv_msgbox_close(fault_dialog_box);
}

static const char *warn_title = "Hmm...";
static const char *error_title = "Whoops!";
static const char *fatal_title = "FATAL";

static const char *get_dialog_title(enum severity s) {
  switch (s) {
  case SEVERITY_WARN:
    return warn_title;
  case SEVERITY_ERROR:
    return error_title;
  case SEVERITY_FATAL:
    return fatal_title;
  default:
    return fatal_title;
  }
}

static void render_fault_dialog(void) {
  const struct fault *f = fault_get();
  if (!f) {
    return;
  }

  fault_dialog_box =
      lv_msgbox_create(NULL); // top level element above any screen
  lv_obj_set_style_text_font(fault_dialog_box, &lv_font_montserrat_16, 0);

  lv_obj_t *backdrop = lv_obj_get_parent(fault_dialog_box);
  lv_obj_set_style_bg_opa(backdrop, LV_OPA_COVER, 0);

  lv_msgbox_add_title(fault_dialog_box, get_dialog_title(f->level));
  lv_obj_t *header = lv_msgbox_get_header(fault_dialog_box);
  lv_obj_set_style_text_color(header, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_color(header, lv_color_hex(0x000000), 0);

  lv_msgbox_add_text_fmt(fault_dialog_box, "%s\n\n%s", f->description, f->hint);

  if (f->level == SEVERITY_WARN || f->level == SEVERITY_ERROR) {
    lv_obj_t *retry_btn =
        lv_msgbox_add_footer_button(fault_dialog_box, "Retry");
    lv_obj_add_event_cb(retry_btn, dialog_retry_btn_handler, LV_EVENT_CLICKED,
                        NULL);
    // lv_obj_set_style_text_font(retry_btn, &lv_font_montserrat_20, 0);
    lv_obj_set_height(retry_btn, 40);
    lv_obj_set_width(retry_btn, 80);
    // lv_obj_set_style_bg_color(retry_btn, lv_palette_main(LV_PALETTE_RED), 0);
  }

  if (f->level == SEVERITY_WARN) {
    lv_obj_t *cancel_btn =
        lv_msgbox_add_footer_button(fault_dialog_box, "Cancel");
    lv_obj_add_event_cb(cancel_btn, dialog_cancel_btn_handler, LV_EVENT_CLICKED,
                        NULL);
    // lv_obj_set_style_text_font(cancel_btn, &lv_font_montserrat_20, 0);
    lv_obj_set_height(cancel_btn, 40);
    lv_obj_set_width(cancel_btn, 80);
    lv_obj_set_style_bg_color(cancel_btn, lv_palette_main(LV_PALETTE_GREY), 0);
  }

  lv_obj_t *footer = lv_msgbox_get_footer(fault_dialog_box);
  lv_obj_set_height(footer, LV_SIZE_CONTENT);
  // no buttons for a fatal fault
}

// -------------------
// ---- UI Thread ----
// -------------------

/*
  UI thread is the only thread that touches lvgl elements.
  This keeps UI updates synchronous; no concurrent lvgl locking required.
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
      // fault dialog logic sits above any screen
      if (ev == UI_EV_FAULT) {
        render_fault_dialog();
      } else {
        next = ui_ctx.active_screen->on_event(ev);
        if (next) {
          ui_ctx.active_screen->exit();
          ui_ctx.active_screen = next;
          ui_ctx.active_screen->enter();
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
