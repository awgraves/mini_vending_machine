#include "ledstrip.h"
#include "ui.h"
#include "vend.h"
#include <lvgl.h>
#include <zephyr/kernel.h>

LV_FONT_DECLARE(custom_montserrat_24);
#define SYMBOL_FILECODE "\xEF\x87\x89"

LV_IMG_DECLARE(qr_code);

/*
  Helpers
*/

static bool initialized = false;
static lv_obj_t *home_screen;
static lv_obj_t *matrix;
static atomic_t selection_latched = ATOMIC_INIT(0);

static const char *btn_map[] = {"A", "B", "C", "\n", "D", "E", "F", NULL};

static void matrix_handler(lv_event_t *e) {
  // handle potential double event by latching the first request to happen
  // and ignoring subsequent selections until the next return to the home screen
  if (!atomic_cas(&selection_latched, 0, 1)) {
    return;
  }
  lv_obj_t *bm = lv_event_get_target_obj(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(bm);

  struct vend_event ev = {
      .type = VEND_EV_ITEM_REQUESTED,
      .payload = id, // same as vend item enum
  };
  vend_post(&ev);
  ui_notify(UI_EV_ITEM_SELECTED);
}

static void initialize_home_lvgl_elements(void) {

  home_screen = lv_obj_create(NULL);

  /* Tabview w/ bar on the right edge */
  lv_obj_t *tabview = lv_tabview_create(home_screen);
  lv_tabview_set_tab_bar_position(tabview, LV_DIR_RIGHT);

  lv_obj_t *content = lv_tabview_get_content(tabview);
  lv_obj_remove_flag(content, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *lv_tabview_home_tab = lv_tabview_add_tab(tabview, LV_SYMBOL_HOME);
  lv_obj_t *lv_tabview_code_tab = lv_tabview_add_tab(tabview, SYMBOL_FILECODE);

  /* Home Tab Content */
  lv_obj_set_style_pad_all(lv_tabview_home_tab, 0, 0);
  matrix = lv_buttonmatrix_create(lv_tabview_home_tab);
  lv_buttonmatrix_set_map(matrix, btn_map);

  lv_buttonmatrix_set_button_ctrl_all(matrix, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
  lv_obj_set_style_text_font(matrix, &lv_font_montserrat_44, 0);
  lv_obj_set_style_radius(matrix, 0, 0);
  lv_obj_set_size(matrix, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_border_width(matrix, 0, 0);

  lv_obj_t *tab_bar = lv_tabview_get_tab_bar(tabview);
  lv_obj_set_style_text_font(tab_bar, &custom_montserrat_24, 0);
  lv_obj_set_style_bg_color(tab_bar, lv_color_hex(0x222831), 0);
  lv_obj_set_style_text_color(tab_bar, lv_color_hex(0xeeeeee), 0);

  lv_obj_add_event_cb(matrix, matrix_handler, LV_EVENT_VALUE_CHANGED, NULL);

  /* Code Tab Styling */
  lv_obj_set_layout(lv_tabview_code_tab, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(lv_tabview_code_tab, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(
      lv_tabview_code_tab,
      LV_FLEX_ALIGN_SPACE_EVENLY, // main axis (vertical): equal gaps
      LV_FLEX_ALIGN_CENTER,       // cross axis: center horizontally
      LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_bg_color(lv_tabview_code_tab,
                            lv_palette_lighten(LV_PALETTE_GREY, 2), 0);
  lv_obj_set_style_bg_opa(lv_tabview_code_tab, LV_OPA_COVER, 0);
  lv_obj_remove_flag(lv_tabview_code_tab, LV_OBJ_FLAG_SCROLLABLE);

  /* Code Tab Content */
  lv_obj_t *img = lv_image_create(lv_tabview_code_tab);
  lv_image_set_src(img, &qr_code);

  lv_obj_t *text_group = lv_obj_create(lv_tabview_code_tab);
  lv_obj_remove_style_all(text_group);
  lv_obj_set_size(text_group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_layout(text_group, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(text_group, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(text_group, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(text_group, 0, 0);

  lv_obj_t *built_by_text = lv_label_create(text_group);
  lv_obj_set_style_text_font(built_by_text, &lv_font_montserrat_16, 0);
  lv_label_set_text(built_by_text, "Designed & Built By");

  lv_obj_t *author_text = lv_label_create(text_group);
  lv_obj_set_style_text_font(author_text, &lv_font_montserrat_24, 0);
  lv_label_set_text(author_text, "Andrew Organist");

  // lowercase 'g' causes text group to take more verticle space
  // offsetting the top padding helps visually balance the qr code gap to top
  // with the text group gap to bottom
  lv_obj_set_style_pad_top(
      lv_tabview_code_tab,
      lv_obj_get_style_pad_bottom(lv_tabview_code_tab, LV_PART_MAIN) + 10, 0);

  initialized = true;
}

static void button_matrix_reset(void) {
  atomic_set(&selection_latched, 0);

  /*
    The touchscreen occassionally doesn't trigger a release on the previous
    button press.

    Forcing LVGL to reset and redraw everything makes the UI
    more reliable.
  */
  lv_indev_reset(NULL,
                 NULL); // drop LVGL's in-progress press on all input devices
  lv_buttonmatrix_set_selected_button(matrix, LV_BUTTONMATRIX_BUTTON_NONE);
  lv_obj_remove_state(matrix, LV_STATE_PRESSED);
  lv_obj_invalidate(matrix); // force a redraw
}

/*
  Public API
*/

void home_enter(void) {
  if (!initialized) {
    initialize_home_lvgl_elements();
  }

  button_matrix_reset();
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
