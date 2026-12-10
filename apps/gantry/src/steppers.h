#pragma once
#include <zephyr/drivers/stepper/stepper_ctrl.h>

#define STEPPER_STEPS_PER_REV 200
#define STEPPER_MICRO_STEPS_SETTING 8
#define STEPPER_MICRO_STEPS_PER_REV                                            \
  (STEPPER_STEPS_PER_REV * STEPPER_MICRO_STEPS_SETTING)

struct stepper;

#define STEPPER_AXIS_COUNT 2
enum stepper_axis { STEPPER_X_AXIS = 0, STEPPER_Y_AXIS };

/*
stepper speeds are mapped to pre-computed nanosecond intervals
to avoid runtime division.
*/
enum stepper_speed {
  STEPPER_SPEED_SLOW, // 20 revs per second
  STEPPER_SPEED_MEDIUM, // 30 revs per second
  STEPPER_SPEED_FAST, // 40 revs per second
  NUM_STEPPER_SPEEDS
};

struct stepper_run_conf {
  enum stepper_speed speed;
  enum stepper_ctrl_direction dir;
};

int steppers_init(void);
struct stepper *stepper_get(enum stepper_axis axis);

void stepper_set_done_event(struct stepper *s, struct k_event *done_ev, uint32_t done_mask);

int stepper_stop(struct stepper *s);

/* Limit related funcs */
bool stepper_get_is_at_limit(struct stepper *s);
int stepper_read_curr_step_count(struct stepper *s, int32_t *pos);
int stepper_run_until_limit_hit(struct stepper *s, uint8_t speed);

int stepper_set_speed(struct stepper *s, enum stepper_speed speed);
int stepper_move_steps(struct stepper *s, int32_t steps);
