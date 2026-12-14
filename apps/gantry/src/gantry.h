#pragma once

enum gantry_pos {
  POS_A,
  POS_B,
  POS_C,
  POS_D,
  POS_E,
  POS_F,
  POS_HOME,
  NUM_GANTRY_POSITIONS
};

int gantry_init(void);

// result int could be 0 if move was successful,
// or if err, could be -ETIMEDOUT for a timeout,
// or -EIO if limit sw failure during calibration
typedef void (*gantry_done_cb_t)(int);

// gantry_work_submit returns 0 if accepted, otherwise -EBUSY.
// only 1 gantry move is allowed to happen at a time.
int gantry_work_submit(enum gantry_pos target_pos, gantry_done_cb_t done_cb);
