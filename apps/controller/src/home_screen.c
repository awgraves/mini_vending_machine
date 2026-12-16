#include "ledstrip.h"
#include "ui.h"
#include "vend.h"
#include <lvgl.h>

LV_FONT_DECLARE(custom_montserrat_24);
#define SYMBOL_FILECODE "\xEF\x87\x89"

/*
  Helpers
*/

static bool initialized = false;
static lv_obj_t *home_screen;

static const char *btn_map[] = {"A", "B", "C", "\n", "D", "E", "F", NULL};

static void matrix_handler(lv_event_t *e) {
  lv_obj_t *bm = lv_event_get_target_obj(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(bm);

  struct vend_event ev = {
      .type = VEND_EV_ITEM_REQUESTED,
      .payload = id, // same as vend item enum
  };
  vend_post(&ev);
  ui_notify(UI_EV_ITEM_SELECTED);
}

/*
  Public API
*/

void home_enter(void) {
  if (!initialized) {
    home_screen = lv_obj_create(NULL);

    /* Tabview w/ bar on the right edge */
    lv_obj_t *tabview = lv_tabview_create(home_screen);
    lv_tabview_set_tab_bar_position(tabview, LV_DIR_RIGHT);

    lv_obj_t *content = lv_tabview_get_content(tabview);
    lv_obj_remove_flag(content, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lv_tabview_tab_0 = lv_tabview_add_tab(tabview, LV_SYMBOL_HOME);
    lv_obj_t *lv_tabview_tab_1 = lv_tabview_add_tab(tabview, SYMBOL_FILECODE);
    lv_obj_t *label_2 = lv_label_create(lv_tabview_tab_1);
    lv_obj_set_align(label_2, LV_ALIGN_CENTER);
    lv_label_set_text(label_2, "Stuff here");

    lv_obj_set_style_pad_all(lv_tabview_tab_0, 0, 0);
    lv_obj_t *matrix = lv_buttonmatrix_create(lv_tabview_tab_0);
    lv_buttonmatrix_set_map(matrix, btn_map);
    lv_obj_set_style_text_font(matrix, &lv_font_montserrat_44, 0);
    lv_obj_set_style_radius(matrix, 0, 0);
    lv_obj_set_size(matrix, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_border_width(matrix, 0, 0);

    lv_obj_t *tab_bar = lv_tabview_get_tab_bar(tabview);
    lv_obj_set_style_text_font(tab_bar, &custom_montserrat_24, 0);
    lv_obj_set_style_bg_color(tab_bar, lv_color_hex(0x222831), 0);
    lv_obj_set_style_text_color(tab_bar, lv_color_hex(0xeeeeee), 0);

    lv_obj_add_event_cb(matrix, matrix_handler, LV_EVENT_VALUE_CHANGED, NULL);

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

void home_exit(void) { return; }

struct screen home_scr = {
    .enter = home_enter,
    .on_event = home_on_event,
    .exit = home_exit,
};
