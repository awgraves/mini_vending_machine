#include "ledstrip.h"
#include "ui.h"
#include <lvgl.h>

/*
  Helpers
*/

static bool initialized = false;
static lv_obj_t *progress_screen;

static void btn_handler(lv_event_t *e) {
  ui_notify(UI_EV_GO_HOME);

  // struct can_frame frame = {
  //     .flags = 0,
  //     .id = CAN_ID_GANTRY_CMD,
  //     .dlc = 1,
  //     .data = {b->target},
  // };

  /* This sending call is non blocking. */
  // can_send(can_dev, &frame, K_NO_WAIT, tx_irq_callback, "Button click");
}

/*
  Public API
*/

void progress_enter(void) {
  if (!initialized) {
    progress_screen = lv_obj_create(NULL);

    lv_obj_t *btn = lv_button_create(progress_screen);
    lv_obj_align(btn, LV_ALIGN_CENTER, 0, 0);
    // lv_obj_align(btn, b->align, b->x_offset, b->y_offset);
    // lv_obj_set_size(btn, 150, 100);
    // lv_obj_add_event_cb(btn, btn_handler, LV_EVENT_CLICKED, b);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text_fmt(label, "Back to Home");
    lv_obj_center(label);

    lv_obj_add_event_cb(btn, btn_handler, LV_EVENT_CLICKED, NULL);

    initialized = true;
  }

  lv_screen_load(progress_screen);
  ledstrip_set_mode(LED_MODE_WHITE);
}

struct screen *progress_on_event(enum ui_event ev) {
  switch (ev) {
  case UI_EV_GO_HOME:
    return &home_scr;
  default:
    return NULL;
  }
}

void progress_exit(void) { return; }

struct screen progress_scr = {
    .enter = progress_enter,
    .on_event = progress_on_event,
    .exit = progress_exit,
};
