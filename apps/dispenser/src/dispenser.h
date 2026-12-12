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

int dispenser_init(void);

// results are:
// 0 if item successfully dispensed
// -ETIMEDOUT if beam broken signal never arrives in time
// -EIO if IR beam indicates a block but never clears: motor may not be working or IR LED is broken
typedef void (*dispenser_done_cb_t)(int err);

// dispenser_work_submit returns 0 if accepted, or -EBUSY if not.
// only 1 dispensing action is allowed to happen at a time.
int dispenser_work_submit(enum cubby_id id, dispenser_done_cb_t done_cb);
