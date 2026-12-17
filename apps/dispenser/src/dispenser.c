#include "dispenser.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/led.h>
#include <zephyr/kernel.h>

#define PHASE_WAIT_MAX_MS 3000
#define BEAM_SIGNAL_STABILIZE_WAIT_MS 3

struct cubby {
  const struct gpio_dt_spec motor;
  const struct gpio_dt_spec beam;
};

#define CUBBY(motor_alias, beam_alias)                                         \
  {.motor = GPIO_DT_SPEC_GET(DT_ALIAS(motor_alias), gpios),                    \
   .beam = GPIO_DT_SPEC_GET(DT_ALIAS(beam_alias), gpios)}

static const struct cubby cubbies[NUM_CUBBIES] = {
    [CUBBY_A] = CUBBY(motora, beama), [CUBBY_B] = CUBBY(motorb, beamb),
    [CUBBY_C] = CUBBY(motorc, beamc), [CUBBY_D] = CUBBY(motord, beamd),
    [CUBBY_E] = CUBBY(motore, beame), [CUBBY_F] = CUBBY(motorf, beamf)};

static const struct led_dt_spec led = LED_DT_SPEC_GET(DT_ALIAS(led));

enum phase {
  MOVE_UNTIL_ITEM_BREAKS_BEAM,
  MOVE_UNTIL_ITEM_CLEARS_BEAM,
  STOP,
};

static const int next_phase_beam_cond[2] = {
    [MOVE_UNTIL_ITEM_BREAKS_BEAM] = 1,
    [MOVE_UNTIL_ITEM_CLEARS_BEAM] = 0,
};

#define DISP_STACK_SIZE 1024
#define DISP_PRIORITY 5

K_THREAD_STACK_DEFINE(disp_stack_area, DISP_STACK_SIZE);

static struct k_work_q disp_work_q;
static void disp_work_fn(struct k_work *w);

K_WORK_DEFINE(disp_work, disp_work_fn);
static atomic_t busy = ATOMIC_INIT(0);

static struct {
  enum cubby_id target;
  dispenser_done_cb_t done_cb;
} req;

/*
  Helpers
*/

static int poll_beam(const struct gpio_dt_spec *beam) {
  int res = gpio_pin_get_dt(beam);
  res ? led_on_dt(&led) : led_off_dt(&led);

  return res;
}

static void disp_work_fn(struct k_work *w) {

  ARG_UNUSED(w);

  const struct cubby *c = &cubbies[req.target];

  int beam_broken = poll_beam(&c->beam);
  enum phase starting_phase;
  enum phase curr_phase;
  starting_phase = curr_phase =
      beam_broken ? MOVE_UNTIL_ITEM_CLEARS_BEAM : MOVE_UNTIL_ITEM_BREAKS_BEAM;

  gpio_pin_set_dt(&c->motor, 1);

  int res = 0;
  bool settling = false;
  k_timepoint_t stable_at;

  while (curr_phase < STOP) {
    bool cond_to_proceed = next_phase_beam_cond[curr_phase];

    k_timepoint_t deadline = sys_timepoint_calc(K_MSEC(PHASE_WAIT_MAX_MS));

    while (true) {
      if (poll_beam(&c->beam) == cond_to_proceed) {
        if (!settling) {
          settling = true;
          stable_at = sys_timepoint_calc(K_MSEC(BEAM_SIGNAL_STABILIZE_WAIT_MS));
        } else if (sys_timepoint_expired(stable_at)) {
          break; // condition held steady long enough to count
        }
      } else {
        settling = false; // did not occur yet or signal bounced
      }

      if (sys_timepoint_expired(deadline)) {
        /*
          if we timeout during a "move until item clears beam" phase,
          the dispenser thinks something is in the way but it didn't move.
          The IR LED might be broken, or the motor may not be functioning.

          if we timeout during a "move until item breaks beam" phase,
          the entire cubby cable may not be connected, or the cubby might not
          have any items in it.
        */
        res = (curr_phase == starting_phase &&
               starting_phase == MOVE_UNTIL_ITEM_CLEARS_BEAM)
                  ? -EIO
                  : -ETIMEDOUT;
        goto done;
      }

      k_msleep(1);
    }

    curr_phase++;
  }

done:
  gpio_pin_set_dt(&c->motor, 0);

  atomic_clear(&busy); // clear the busy flag before notifying of completion
  // to avoid potential immediate followup request being blocked
  if (req.done_cb) {
    req.done_cb(res);
  }
};

/*
  Public API
*/

int dispenser_init(void) {
  atomic_clear(&busy);

  if (!led_is_ready_dt(&led)) {
    return -ENODEV;
  }

  for (int i = 0; i < NUM_CUBBIES; i++) {
    const struct cubby *c = &cubbies[i];

    if (!gpio_is_ready_dt(&c->motor)) {
      return -ENODEV;
    }
    gpio_pin_configure_dt(&c->motor, GPIO_OUTPUT_INACTIVE);

    if (!gpio_is_ready_dt(&c->beam)) {
      return -ENODEV;
    }
    gpio_pin_configure_dt(&c->beam, GPIO_INPUT);
  }

  k_work_queue_init(&disp_work_q);
  k_work_queue_start(&disp_work_q, disp_stack_area,
                     K_THREAD_STACK_SIZEOF(disp_stack_area), DISP_PRIORITY,
                     NULL);

  return 0;
}

int dispenser_work_submit(enum cubby_id id, dispenser_done_cb_t done_cb) {
  if (!atomic_cas(&busy, 0, 1)) {
    return -EBUSY;
  }

  req.target = id;
  req.done_cb = done_cb;

  k_work_submit_to_queue(&disp_work_q, &disp_work);

  return 0;
}
