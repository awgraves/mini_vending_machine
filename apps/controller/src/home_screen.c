#include "ledstrip.h"
#include "ui.h"
#include "vend.h"
#include <lvgl.h>

struct button {
  const char *name;
  enum vend_item target;
  lv_align_t align;
  int32_t x_offset;
  int32_t y_offset;
  uint32_t cnt;
};

#define BUTTON(NAME, TARGET, ALIGN, X, Y)                                      \
  {.name = NAME,                                                               \
   .target = TARGET,                                                           \
   .align = ALIGN,                                                             \
   .x_offset = X,                                                              \
   .y_offset = Y,                                                              \
   .cnt = 0}

static struct button buttons[] = {
    BUTTON("A", VEND_ITEM_A, LV_ALIGN_TOP_LEFT, 10, 10),
    BUTTON("B", VEND_ITEM_B, LV_ALIGN_TOP_MID, 0, 10),
    BUTTON("C", VEND_ITEM_C, LV_ALIGN_TOP_RIGHT, -10, 10),
    BUTTON("D", VEND_ITEM_D, LV_ALIGN_LEFT_MID, 10, 10),
    BUTTON("E", VEND_ITEM_E, LV_ALIGN_CENTER, 0, 10),
    BUTTON("F", VEND_ITEM_F, LV_ALIGN_RIGHT_MID, -10, 10)};

#define NUM_BUTTONS (sizeof(buttons) / sizeof(struct button))

static void btn_handler(lv_event_t *e) {
  struct button *b = (struct button *)lv_event_get_user_data(e);

  b->cnt++; // reminder to self, not thread safe!

  lv_obj_t *obj = lv_event_get_target_obj(e);
  lv_obj_t *label = lv_obj_get_child(obj, 0);
  lv_label_set_text_fmt(label, "%s: %u", b->name, b->cnt);

  struct vend_event ev = {
      .type = VEND_EV_ITEM_REQUESTED,
      .payload = b->target,
  };
  vend_post(&ev);
  ui_notify(UI_EV_ITEM_SELECTED);
}

/*
  Helpers
*/

static bool initialized = false;
static lv_obj_t *home_screen;

/*
  Public API
*/

void home_enter(void) {
  if (!initialized) {
    home_screen = lv_obj_create(NULL);

    for (int i = 0; i < NUM_BUTTONS; i++) {
      struct button *b = &buttons[i];
      lv_obj_t *btn = lv_button_create(home_screen);
      lv_obj_align(btn, b->align, b->x_offset, b->y_offset);
      lv_obj_set_size(btn, 150, 100);
      lv_obj_add_event_cb(btn, btn_handler, LV_EVENT_CLICKED, b);

      lv_obj_t *label = lv_label_create(btn);
      lv_label_set_text_fmt(label, "%s: %d", b->name, b->cnt);
      lv_obj_center(label);
    }

    initialized = true;
  }

  lv_screen_load(home_screen);
  ledstrip_set_mode(LED_MODE_PHASE_EFFECT);
}

struct screen *home_on_event(enum ui_event ev) {
  switch (ev) {
  case UI_EV_ITEM_SELECTED:
    return &progress_scr;
  default:
    return NULL;
  }
}

void home_exit(void) {
  // not sure yet if destroying is best approach?
  return;
}

struct screen home_scr = {
    .enter = home_enter,
    .on_event = home_on_event,
    .exit = home_exit,
};
