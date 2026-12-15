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
};

#define BUTTON(NAME, TARGET, ALIGN, X, Y)                                      \
  {                                                                            \
      .name = NAME,                                                            \
      .target = TARGET,                                                        \
      .align = ALIGN,                                                          \
      .x_offset = X,                                                           \
      .y_offset = Y,                                                           \
  }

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

// static const char *btn_map[] = {"A", "B", "C", "\n", "D", "E", "F", NULL};

/*
  Public API
*/

void home_enter(void) {
  if (!initialized) {
    home_screen = lv_obj_create(NULL);

    // lv_obj_t *matrix = lv_buttonmatrix_create(home_screen);
    // lv_obj_align(matrix, LV_ALIGN_TOP_MID, 0, 10);
    // lv_obj_set_size(matrix, 460, 250);
    // lv_buttonmatrix_set_map(matrix, btn_map);

    // static lv_style_t btn_style;
    // lv_style_init(&btn_style);
    // 0xfb382b redish
    // lv_style_set_bg_color(&btn_style, lv_color_hex(0x4f4b4b));
    // lv_style_set_border_width(&style1, 2);

    for (int i = 0; i < NUM_BUTTONS; i++) {
      struct button *b = &buttons[i];
      lv_obj_t *btn = lv_button_create(home_screen);
      // lv_obj_add_style(btn, &btn_style, 0);

      lv_obj_align(btn, b->align, b->x_offset, b->y_offset);
      lv_obj_set_size(btn, 150, 100);
      lv_obj_add_event_cb(btn, btn_handler, LV_EVENT_CLICKED, b);

      lv_obj_t *label = lv_label_create(btn);
      lv_label_set_text_static(label, b->name);
      lv_obj_set_style_text_font(label, &lv_font_montserrat_44, 0);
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
