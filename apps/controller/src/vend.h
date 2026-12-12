#pragma once

// vend_items are requested by users
enum vend_item {
  VEND_ITEM_A,
  VEND_ITEM_B,
  VEND_ITEM_C,
  VEND_ITEM_D,
  VEND_ITEM_E,
  VEND_ITEM_F
};

static inline int is_valid_item(enum vend_item item) {
  return (item >= VEND_ITEM_A && item <= VEND_ITEM_F);
}

#define VEND_ITEM_REQUEST_DEFINE(item) {.type = VEND_EV_ITEM_REQUEST, .payload = item}

// vend targets are for moves / dispenses
enum vend_target {
  VEND_TARGET_A,
  VEND_TARGET_B,
  VEND_TARGET_C,
  VEND_TARGET_D,
  VEND_TARGET_E,
  VEND_TARGET_F,
  VEND_TARGET_HOME // moves only (no dispense)
};

enum step_type { STEP_TYPE_MOVE, STEP_TYPE_DISPENSE };

#define VEND_STEP_RESULT_DEFINE(ev_type, step_type) {.type = ev_type, .payload = step_type}

enum vend_event_type {
  /* User Requests */
  VEND_EV_ITEM_REQUESTED,
  VEND_EV_RETRY_REQUESTED,
  VEND_EV_CANCEL_REQUESTED,
  
  /* Step Results */
  VEND_EV_STEP_RESULT_OK,
  VEND_EV_STEP_RESULT_TIMEOUT_REPORTED, // reported by the requested dependency
  VEND_EV_STEP_RESULT_IO_ERR_REPORTED, // same as above

  // TODO: internal timeout handle?
};

struct vend_event {
  enum vend_event_type type;
  int payload;
};

struct vend_config {
  int (*move_submit)(enum vend_target target);
  int (*dispense_submit)(enum vend_target target);
  void (*vend_done_cb)(void);
};

int vend_init(struct vend_config *config);

int vend_post(struct vend_event *ev);
