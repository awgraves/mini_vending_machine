#include "fault.h"
#include "ledstrip.h"
#include "ui.h"
#include "vend.h"
#include <lvgl.h>

/*
  Helpers
*/

static bool initialized = false;
static lv_obj_t *progress_screen;
static lv_obj_t *title_text;

static const char *dispense_title_text = "Dispensing...";
static const char *canceled_title_text = "CANCELED";

/*
  Public API
*/

void progress_enter(void) {
  if (!initialized) {
    progress_screen = lv_obj_create(NULL);

    title_text = lv_label_create(progress_screen);
    lv_obj_center(title_text);

    initialized = true;
  }

  lv_label_set_text(title_text, dispense_title_text);

  lv_screen_load(progress_screen);
  ledstrip_set_mode(LED_MODE_RED);
}

struct screen *progress_on_event(enum ui_event ev) {
  struct vend_event v;

  switch (ev) {
  case UI_EV_GO_HOME:
    return &home_scr;
  case UI_EV_CANCEL_REQUESTED:
    lv_label_set_text(title_text, canceled_title_text);
    v.type = VEND_EV_CANCEL_REQUESTED;
    v.payload = 0;
    fault_clear();
    vend_post(&v);
    return NULL;
  case UI_EV_RETRY_REQUESTED:
    v.type = VEND_EV_RETRY_REQUESTED;
    v.payload = 0;
    fault_clear();
    vend_post(&v);
    return NULL;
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
