#pragma once

enum ui_event {
  UI_EV_BOOT_COMPLETE,
  UI_EV_ITEM_SELECTED,
  UI_EV_STEP_SUCCESS,
  UI_EV_STEP_TIMEOUT,
  UI_EV_GO_HOME,
  UI_EV_FAULT,
};

struct screen {
  void (*enter) (void);
  struct screen *(*on_event)(enum ui_event ev); // NULL return keeps same screen active
  void (*exit) (void);
};

extern struct screen home_scr;
extern struct screen progress_scr;
// extern struct screen error;

int ui_init(void);
int ui_notify(enum ui_event ev);

// all UI ctx functions should be thread-safe
int ui_ctx_get_selected_item(void);
int ui_ctx_set_seleted_item(int item);
