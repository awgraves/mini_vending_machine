#include "gantry.h"
#include "steppers.h"
#include "zephyr/sys/clock.h"
#include <zephyr/drivers/led.h>
#include <zephyr/kernel.h>

#define NORMAL_MOVE_TIMEOUT_SECONDS 15
#define CALIBRATION_PULLBACK_MOVE_TIMEOUT_SECONDS 5

#define STEPPER_MICRO_STEPS_PER_REV                                            \
  (STEPPER_STEPS_PER_REV * STEPPER_MICRO_STEPS_SETTING)

#define Y_AXIS_MM_PER_REV 8 // T8 leadscrew
#define Y_AXIS_MICRO_STEPS_PER_MM                                              \
  (STEPPER_MICRO_STEPS_PER_REV / Y_AXIS_MM_PER_REV)
#define Y_AXIS_MAX_DISTANCE_IN_MM 180

#define X_AXIS_MM_PER_REV 40 // 20 tooth x 2mm
#define X_AXIS_MICRO_STEPS_PER_MM                                              \
  (STEPPER_MICRO_STEPS_PER_REV / X_AXIS_MM_PER_REV)
#define X_AXIS_MAX_DISTANCE_IN_MM 310

#define HOMING_SPEED_Y STEPPER_SPEED_MEDIUM
#define MAX_SPEED_Y STEPPER_SPEED_FAST
#define HOMING_SPEED_X STEPPER_SPEED_SLOW
#define MAX_SPEED_X STEPPER_SPEED_FAST

static const struct led_dt_spec led = LED_DT_SPEC_GET(DT_ALIAS(led0));

struct coords_in_mm {
  uint32_t x;
  uint32_t y;
};

#define COL_1 300
#define COL_2 210
#define COL_3 120
#define TOP_ROW 170
#define BOTTOM_ROW 0

BUILD_ASSERT(COL_1 <= X_AXIS_MAX_DISTANCE_IN_MM, "COL_1 exceeds X travel");
BUILD_ASSERT(COL_2 <= X_AXIS_MAX_DISTANCE_IN_MM, "COL_2 exceeds X travel");
BUILD_ASSERT(COL_3 <= X_AXIS_MAX_DISTANCE_IN_MM, "COL_3 exceeds X travel");
BUILD_ASSERT(TOP_ROW <= Y_AXIS_MAX_DISTANCE_IN_MM, "TOP_ROW exceeds Y travel");
BUILD_ASSERT(BOTTOM_ROW <= Y_AXIS_MAX_DISTANCE_IN_MM,
             "BOTTOM_ROW exceeds Y travel");

static const struct coords_in_mm positions[NUM_GANTRY_POSITIONS] = {
    [POS_HOME] = {.x = 0, .y = 0},
    [POS_A] = {.x = COL_1, .y = TOP_ROW},
    [POS_B] = {.x = COL_2, .y = TOP_ROW},
    [POS_C] = {.x = COL_3, .y = TOP_ROW},
    [POS_D] = {.x = COL_1, .y = BOTTOM_ROW},
    [POS_E] = {.x = COL_2, .y = BOTTOM_ROW},
    [POS_F] = {.x = COL_3, .y = BOTTOM_ROW}};

static struct k_event gantry_events;
#define EVENT_X_DONE BIT(0)
#define EVENT_Y_DONE BIT(1)

struct axis {
  struct stepper *stepper;
  uint32_t micro_steps_per_mm;
  uint32_t max_distance_in_mm;
  uint32_t done_bit;
};

struct gantry {
  bool calibrated;
  struct axis x;
  struct axis y;
  atomic_t busy;
};

static struct {
  enum gantry_pos target;
  gantry_done_cb_t done_cb;
} req;

static struct gantry gantry;

#define GANTRY_STACK_SIZE 1024
#define GANTRY_PRIORITY 5

K_KERNEL_STACK_DEFINE(gantry_stack_area, GANTRY_STACK_SIZE);

static struct k_work_q gantry_work_q;
static void gantry_work_fn(struct k_work *w);

K_WORK_DEFINE(gantry_work, gantry_work_fn);

/*
  Helpers
*/

// -------------------
// --- Conversions ---
// -------------------

static inline int32_t millimeters_to_steps(struct axis *a, int32_t mm) {
  return a->micro_steps_per_mm * mm;
}

// note: must be sure to call this only after calibration
static inline int32_t get_curr_axis_pos_in_mm(struct axis *a) {
  int32_t pos;
  stepper_read_curr_step_count(a->stepper, &pos);
  return pos / a->micro_steps_per_mm;
}

static inline const struct coords_in_mm *
get_coords_for_position(enum gantry_pos pos) {
  return &positions[pos];
}

// --------------
// ---- Wait ----
// --------------
static int wait_for_axes(uint32_t axes_mask, int timeout_s) {
  uint32_t done = 0;

  k_timepoint_t deadline = sys_timepoint_calc(K_SECONDS(timeout_s));

  int res = 0;

  while ((done & axes_mask) != axes_mask) {
    uint32_t ev = k_event_wait(&gantry_events, (~done & axes_mask), false,
                               sys_timepoint_timeout(deadline));

    if (ev == 0) {
      res = -ETIMEDOUT;
      break;
    }

    done |= ev & axes_mask;
  }

  k_event_clear(&gantry_events, EVENT_X_DONE | EVENT_Y_DONE);

  return res;
}

// -----------------------------
// ---- Movement Primitives ----
// -----------------------------
static void axis_move_to_mm_pos(struct axis *a, int target_mm, uint8_t speed) {
  int32_t move_delta = target_mm - get_curr_axis_pos_in_mm(a);

  if (target_mm == 0) {
    stepper_run_until_limit_hit(a->stepper, speed);
  } else {
    stepper_set_speed(a->stepper, speed);
    stepper_move_steps(a->stepper, millimeters_to_steps(a, move_delta));
  }
}

static int axis_move_and_wait(struct axis *a, int target_mm, uint8_t speed,
                              int timeout_s) {
  axis_move_to_mm_pos(a, target_mm, speed);
  return wait_for_axes(a->done_bit, timeout_s);
}

// ---------------------
// ---- Calibration ----
// ---------------------

static int axis_calibrate(struct axis *a) {
  /*
    If the switch is already engaged, back things up slightly,
    then assert it is no longer engaged before proceeding.
    This adds extra assurance that an engaged switch signal is an accurate
    reading.
  */
  struct stepper *s = a->stepper;
  uint8_t speed = (a == &gantry.x) ? HOMING_SPEED_X : HOMING_SPEED_Y;

  int res;

  if (stepper_get_is_at_limit(s)) {
    stepper_set_speed(s, speed);
    stepper_move_steps(s, millimeters_to_steps(a, 10));
    res = wait_for_axes(a->done_bit, CALIBRATION_PULLBACK_MOVE_TIMEOUT_SECONDS);
    if (res != 0) {
      return res;
    }
    k_msleep(100);
    if (stepper_get_is_at_limit(s)) {
      return -EIO;
    }
  }

  stepper_run_until_limit_hit(s, speed);
  res = wait_for_axes(a->done_bit, NORMAL_MOVE_TIMEOUT_SECONDS);
  if (res != 0) {
    return res;
  }
  if (!stepper_get_is_at_limit(s)) {
    return -EIO;
  }

  return 0;
}

static int gantry_calibrate(void) {
  int res = axis_calibrate(&gantry.y);
  if (res == 0) {
    res = axis_calibrate(&gantry.x);
  }

  gantry.calibrated = res == 0;
  return res;
}

// ---------------------------
// ---- Movement handlers ----
// ---------------------------

static int gantry_move_to_home(void) {
  struct coords_in_mm home = positions[POS_HOME];

  int res = axis_move_and_wait(&gantry.y, home.y, HOMING_SPEED_Y, 30);
  if (res == 0) {
    res = axis_move_and_wait(&gantry.x, home.x, HOMING_SPEED_X, 30);
  }

  return res;
}

static int gantry_move_to_cubby(enum gantry_pos pos) {
  int res;
  int curr_x = get_curr_axis_pos_in_mm(&gantry.x);
  int curr_y = get_curr_axis_pos_in_mm(&gantry.y);

  // recalibrate on every move from home to ensure accuracy.
  if (!gantry.calibrated || (curr_x + curr_y == 0)) {
    res = gantry_calibrate();
    if (res != 0) {
      return res; // prevent originally requested move
    }
    k_msleep(500); // smoother movement with slight pause
  }

  const struct coords_in_mm *target = get_coords_for_position(pos);

  /*
    Note #1: always move x axis first, then y!
    The basket needs to move left out from underneath the LCD front panel
    before it has veritical clearance.


    Note #2: move from cubby peer to peer should be just as slow as if moving
    home. These types of moves occur when there is already a payload in the
    basket.
  */
  // a non-zero curr X axis indicates we're at a cubby
  bool currently_at_cubby = get_curr_axis_pos_in_mm(&gantry.x) != 0;
  uint8_t x_move_speed = currently_at_cubby ? HOMING_SPEED_X : MAX_SPEED_X;
  uint8_t y_move_speed = currently_at_cubby ? HOMING_SPEED_Y : MAX_SPEED_Y;

  axis_move_to_mm_pos(&gantry.x, target->x, x_move_speed);
  res = wait_for_axes(gantry.x.done_bit, NORMAL_MOVE_TIMEOUT_SECONDS);
  if (res != 0) {
    return res;
  }
  axis_move_to_mm_pos(&gantry.y, target->y, y_move_speed);
  res = wait_for_axes(gantry.y.done_bit, NORMAL_MOVE_TIMEOUT_SECONDS);

  return res;
}

// ---------------------
// ---- Work Thread ----
// ---------------------

static void gantry_work_fn(struct k_work *w) {
  ARG_UNUSED(w);

  int res = req.target == POS_HOME ? gantry_move_to_home()
                                   : gantry_move_to_cubby(req.target);
  led_off_dt(&led);
  atomic_clear(&gantry.busy); // clear the busy flag before the callback
  // in case the done_cb immediately triggers a new move request
  // once notified the previous had finished

  if (req.done_cb) {
    req.done_cb(res);
  }
}

/*
  Public API
*/

int gantry_init(void) {
  int ret;
  if ((ret = steppers_init()) < 0) {
    return ret;
  }

  if (!led_is_ready_dt(&led)) {
    // ok if this fails for some reason,
    // just an indicator light
    printk("led failed to init\n");
  }

  gantry.calibrated = false;
  atomic_clear(&gantry.busy);

  gantry.x = (struct axis){
      .stepper = stepper_get(STEPPER_X_AXIS),
      .micro_steps_per_mm = X_AXIS_MICRO_STEPS_PER_MM,
      .max_distance_in_mm = X_AXIS_MAX_DISTANCE_IN_MM,
      .done_bit = EVENT_X_DONE,
  };
  gantry.y = (struct axis){
      .stepper = stepper_get(STEPPER_Y_AXIS),
      .micro_steps_per_mm = Y_AXIS_MICRO_STEPS_PER_MM,
      .max_distance_in_mm = Y_AXIS_MAX_DISTANCE_IN_MM,
      .done_bit = EVENT_Y_DONE,
  };

  k_event_init(&gantry_events);
  stepper_set_done_event(gantry.x.stepper, &gantry_events, gantry.x.done_bit);
  stepper_set_done_event(gantry.y.stepper, &gantry_events, gantry.y.done_bit);

  k_work_queue_init(&gantry_work_q);
  k_work_queue_start(&gantry_work_q, gantry_stack_area,
                     K_THREAD_STACK_SIZEOF(gantry_stack_area), GANTRY_PRIORITY,
                     NULL);

  return 0;
}

int gantry_work_submit(enum gantry_pos pos, gantry_done_cb_t done_cb) {
  if (!atomic_cas(&gantry.busy, 0, 1)) {
    return -EBUSY;
  }

  req.target = pos;
  req.done_cb = done_cb;

  // work fn is responsible for clearing busy flag when completed
  led_on_dt(&led);
  k_work_submit_to_queue(&gantry_work_q, &gantry_work);

  return 0;
}
