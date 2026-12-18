#include "ui.h"
#include <lvgl.h>
#include <zephyr/kernel.h>

LV_IMG_DECLARE(ao_embedded_logo);
LV_FONT_DECLARE(ibm_bios_16_lv);

#define BLINK_MS 300
#define TYPING_MS 25
#define GLYPH_W 16
#define GLYPH_H 16
#define CURSOR_W (GLYPH_W - 2)
#define CURSOR_H (GLYPH_H + 4)
#define CURSOR_Y_TEXT_OFFSET 3

#define SPLASH_TEXT "AO Embedded"
#define SPLASH_TEXT_LEN (sizeof(SPLASH_TEXT) - 1)

#define COPYRIGHT_TEXT "Copyright 2026"

enum splash_phase { PH_BLINK_IN, PH_TYPE, PH_BLINK_OUT, PH_DONE };

static struct {
  lv_obj_t *screen;
  lv_obj_t *label;
  lv_obj_t *cursor;
  lv_obj_t *copyright;
  lv_timer_t *timer;
  enum splash_phase phase;
  uint8_t step;
  char buf[SPLASH_TEXT_LEN + 1];
} sp;

/*
  Helpers
*/

static void cursor_set_visible(bool on) {
  if (on) {
    lv_obj_remove_flag(sp.cursor, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(sp.cursor, LV_OBJ_FLAG_HIDDEN);
  }
}

static void cursor_move_to_char(uint8_t n) {
  lv_obj_set_x(sp.cursor, n * GLYPH_W);
}

static void splash_tick(lv_timer_t *t) {
  switch (sp.phase) {
  case PH_BLINK_IN:
    // 2 blinks, ends hidden: toggle on ticks 1-3, then start typing on tick 4
    if (++sp.step < 4) {
      cursor_set_visible(sp.step % 2 == 0);
    } else {
      sp.phase = PH_TYPE;
      sp.step = 0;
      lv_timer_set_period(t, TYPING_MS);
    }
    break;

  case PH_TYPE:
    sp.buf[sp.step] = SPLASH_TEXT[sp.step];
    sp.buf[++sp.step] = '\0';
    lv_label_set_text(sp.label, sp.buf);
    if (sp.step >= SPLASH_TEXT_LEN) {
      cursor_move_to_char(sp.step);
      lv_obj_remove_flag(sp.copyright, LV_OBJ_FLAG_HIDDEN);
      sp.phase = PH_BLINK_OUT;
      sp.step = 0;
      lv_timer_set_period(t, BLINK_MS);
    }
    break;

  case PH_BLINK_OUT:
    cursor_set_visible(sp.step % 2 == 0);
    if (++sp.step >= 6) {
      sp.phase = PH_DONE;
    }
    break;

  case PH_DONE:
    lv_timer_delete(t);
    sp.timer = NULL;
    ui_notify(UI_EV_BOOT_COMPLETE);
    break;
  }
}

/*
  Public API
*/

void boot_enter(void) {
  sp.screen = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(sp.screen, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(sp.screen, LV_OPA_COVER, 0);
  lv_obj_remove_flag(sp.screen, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(sp.screen, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(sp.screen, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(sp.screen, 20, 0);

  lv_obj_t *logo = lv_image_create(sp.screen);
  lv_image_set_src(logo, &ao_embedded_logo);

  // text box is fixed size so the text doesn't shift as it types
  lv_obj_t *box = lv_obj_create(sp.screen);
  lv_obj_remove_style_all(box);
  lv_obj_set_size(box, (SPLASH_TEXT_LEN + 1) * GLYPH_W, CURSOR_H);

  sp.label = lv_label_create(box);
  lv_obj_set_style_text_font(sp.label, &ibm_bios_16_lv, 0);
  lv_obj_set_style_text_color(sp.label, lv_color_black(), 0);
  lv_label_set_text(sp.label, "");
  lv_obj_set_pos(sp.label, 0, CURSOR_Y_TEXT_OFFSET);

  sp.cursor = lv_obj_create(box);
  lv_obj_remove_style_all(sp.cursor);
  lv_obj_set_size(sp.cursor, CURSOR_W, CURSOR_H);
  lv_obj_set_style_bg_color(sp.cursor, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(sp.cursor, LV_OPA_COVER, 0);
  lv_obj_set_pos(sp.cursor, 0, 0);

  sp.copyright = lv_label_create(sp.screen);
  lv_obj_add_flag(sp.copyright, LV_OBJ_FLAG_FLOATING); // out of the flex flow
  // lv_obj_set_style_margin_top(sp.copyright, 15, 0);
  lv_obj_set_style_text_font(sp.copyright, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(sp.copyright, lv_color_black(), 0);
  lv_label_set_text(sp.copyright, COPYRIGHT_TEXT);
  lv_obj_align(sp.copyright, LV_ALIGN_BOTTOM_MID, 0, -GLYPH_H);
  lv_obj_add_flag(sp.copyright, LV_OBJ_FLAG_HIDDEN);

  sp.buf[0] = '\0';
  sp.phase = PH_BLINK_IN;
  sp.step = 0;
  cursor_set_visible(true); // original starts with the cursor drawn
  lv_screen_load(sp.screen);
  sp.timer = lv_timer_create(splash_tick, BLINK_MS, NULL);
}

struct screen *boot_on_event(enum ui_event ev) {
  switch (ev) {
  case UI_EV_BOOT_COMPLETE:
    return &home_scr;
  default:
    return NULL;
  }
}

void boot_exit(void) {
  // free heap allocated LVGL objects
  // as this screen is only shown once at boot.
  // lv_obj_delete_async defers the actual freeing of memory
  // until the next call to lv_timer_handle when the next screen will be
  // rendered
  lv_obj_delete_async(sp.screen);
  return;
}

struct screen boot_scr = {
    .enter = boot_enter,
    .on_event = boot_on_event,
    .exit = boot_exit,
};
