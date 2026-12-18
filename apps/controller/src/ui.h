#pragma once

enum ui_event {
  UI_EV_BOOT_COMPLETE,
  UI_EV_ITEM_SELECTED,
  UI_EV_STEP_SUCCESS,
  UI_EV_VEND_DONE,
  UI_EV_FAULT,
  UI_EV_RETRY_REQUESTED,
  UI_EV_CANCEL_REQUESTED,
};

struct screen {
  void (*enter) (void);
  struct screen *(*on_event)(enum ui_event ev); // NULL return keeps same screen active
  void (*exit) (void);
};

extern struct screen boot_scr;
extern struct screen home_scr;
extern struct screen progress_scr;

int ui_init(void);
int ui_notify(enum ui_event ev);
