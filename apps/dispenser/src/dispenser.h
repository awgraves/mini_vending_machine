#pragma once

enum cubby_id {
  CUBBY_A,
  CUBBY_B,
  CUBBY_C,
  CUBBY_D,
  CUBBY_E,
  CUBBY_F,
  NUM_CUBBIES
};

enum dispenser_result {
  DISPENSER_OK,
  DISPENSER_ERR_TIMEOUT,
};

int dispenser_init(void);

typedef void (*dispenser_done_cb_t)(enum dispenser_result res);

// dispenser_work_submit returns 0 if accepted, or -EBUSY if not.
// only 1 dispensing action is allowed to happen at a time.
int dispenser_work_submit(enum cubby_id id, dispenser_done_cb_t done_cb);
