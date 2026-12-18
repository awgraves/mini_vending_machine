#include "fault.h"
#include "ledstrip.h"
#include "ui.h"
#include "vend.h"
#include <lvgl.h>
#include <zephyr/kernel.h>

/*
  Helpers
*/

static bool initialized = false;
static lv_obj_t *progress_screen;
static lv_obj_t *title_text;
static lv_obj_t *steps_box;
static lv_obj_t *step_spinner;

#define CHECK_COL_W 30

static const int32_t col_dsc[] = {CHECK_COL_W, LV_GRID_FR(1),
                                  LV_GRID_TEMPLATE_LAST};
static const int32_t row_dsc[] = {LV_GRID_CONTENT, LV_GRID_CONTENT,
                                  LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};

static const char *dispense_title_text = "Dispensing...";
static const char *canceled_title_text =
    "#ff0000 " LV_SYMBOL_CLOSE "# CANCELED";

struct step {
  const char *text;
  lv_obj_t *check_space; // fixed-size cell: holds the check label or spinner
  lv_obj_t *check_label;
  lv_obj_t *text_label;
};

#define STEP_DEFINE(t) {.text = t, .check_space = NULL, .text_label = NULL}
#define NUM_STEPS 3

static struct step steps[NUM_STEPS] = {STEP_DEFINE("Move to cubby"),
                                       STEP_DEFINE("Dispense item"),
                                       STEP_DEFINE("Move home")};

static uint8_t curr_step_idx = 0;

static void step_init(uint8_t idx) {
  struct step *s = &steps[idx];

  // Column 0: fixed-size icon cell
  s->check_space = lv_obj_create(steps_box);
  lv_obj_remove_style_all(s->check_space);
  lv_obj_set_size(s->check_space, CHECK_COL_W, CHECK_COL_W);
  lv_obj_remove_flag(s->check_space, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_grid_cell(s->check_space, LV_GRID_ALIGN_CENTER, 0,
                       1,                             // column 0, span 1
                       LV_GRID_ALIGN_CENTER, idx, 1); // row idx, span 1

  s->check_label = lv_label_create(s->check_space);
  lv_label_set_text(s->check_label, "");
  lv_obj_set_style_text_font(s->check_label, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(s->check_label, lv_palette_main(LV_PALETTE_BLUE),
                              0);
  lv_obj_center(s->check_label);

  // Column 1: text, left-aligned, fills the rest of the width
  s->text_label = lv_label_create(steps_box);
  lv_label_set_text_static(s->text_label, s->text);
  lv_obj_set_grid_cell(s->text_label, LV_GRID_ALIGN_START, 1, 1,
                       LV_GRID_ALIGN_CENTER, idx, 1);
}

static void update_steps(void) {
  for (int i = 0; i < NUM_STEPS; i++) {
    struct step *s = &steps[i];
    lv_label_set_text(s->check_label, i < curr_step_idx ? LV_SYMBOL_OK : "");

    if (i == curr_step_idx) {
      lv_obj_set_parent(step_spinner, s->check_space);
      lv_obj_remove_flag(step_spinner, LV_OBJ_FLAG_HIDDEN);
    }
  }

  if (curr_step_idx >= NUM_STEPS) {
    lv_obj_add_flag(step_spinner, LV_OBJ_FLAG_HIDDEN);
  }
}

/*
  Public API
*/

void progress_enter(void) {
  if (!initialized) {
    /* screen */
    progress_screen = lv_obj_create(NULL);

    /* Main flex area */
    lv_obj_set_layout(progress_screen, LV_LAYOUT_FLEX);
    lv_obj_set_align(progress_screen, LV_ALIGN_CENTER);
    lv_obj_set_size(progress_screen, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(progress_screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(progress_screen, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    title_text = lv_label_create(progress_screen);
    lv_obj_remove_style_all(title_text);
    lv_obj_set_style_text_font(title_text, &lv_font_montserrat_44, 0);
    lv_label_set_recolor(title_text, true);

    /* progress steps */
    steps_box = lv_obj_create(progress_screen);
    lv_obj_set_style_margin_top(steps_box, 20, 0);
    lv_obj_remove_flag(steps_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(steps_box, LV_PCT(50), LV_SIZE_CONTENT);
    lv_obj_set_layout(steps_box, LV_LAYOUT_GRID);
    lv_obj_set_grid_dsc_array(steps_box, col_dsc, row_dsc);
    lv_obj_set_style_pad_row(steps_box, 8, 0);
    lv_obj_set_style_pad_column(steps_box, 10, 0);

    for (int i = 0; i < NUM_STEPS; i++) {
      step_init(i);
    }

    // One spinner, created once and moved between cells
    step_spinner = lv_spinner_create(steps_box); // parent gets changed later
    lv_obj_set_size(step_spinner, 24, 24);
    lv_obj_set_style_arc_width(step_spinner, 4,
                               LV_PART_MAIN); // background ring
    lv_obj_set_style_arc_width(step_spinner, 4,
                               LV_PART_INDICATOR); // spinning arc
    lv_obj_add_flag(step_spinner, LV_OBJ_FLAG_HIDDEN);

    initialized = true;
  }

  lv_label_set_text(title_text, dispense_title_text);

  curr_step_idx = 0;
  update_steps();

  lv_obj_remove_flag(steps_box, LV_OBJ_FLAG_HIDDEN);

  lv_screen_load(progress_screen);
  ledstrip_set_mode(LED_MODE_RED);
}

struct screen *progress_on_event(enum ui_event ev) {
  struct vend_event v;

  switch (ev) {
  case UI_EV_VEND_DONE:
    return &home_scr;
  case UI_EV_CANCEL_REQUESTED:
    v.type = VEND_EV_CANCEL_REQUESTED;
    fault_clear();
    vend_post(&v);

    lv_obj_add_flag(steps_box, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text_static(title_text, canceled_title_text);
    return NULL;
  case UI_EV_RETRY_REQUESTED:
    v.type = VEND_EV_RETRY_REQUESTED;
    fault_clear();
    vend_post(&v);
    return NULL;
  case UI_EV_STEP_SUCCESS:
    curr_step_idx++;
    update_steps();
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
