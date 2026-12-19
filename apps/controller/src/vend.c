#include "vend.h"
#include "fault.h"
#include <zephyr/kernel.h>

// -----------------------------------
// ---- Step & Sequencing Defines ----
// -----------------------------------

enum step_type { STEP_TYPE_MOVE, STEP_TYPE_DISPENSE };

struct step {
  enum step_type type;
  enum vend_target target;
};

#define MOVE_STEP_DEFINE(n)                                                    \
  struct step move_##n = {.type = STEP_TYPE_MOVE, .target = VEND_TARGET_##n}
#define DISPENSE_STEP_DEFINE(n)                                                \
  struct step disp_##n = {.type = STEP_TYPE_DISPENSE, .target = VEND_TARGET_##n}

FOR_EACH(MOVE_STEP_DEFINE, (;), A, B, C, D, E, F, HOME);
FOR_EACH(DISPENSE_STEP_DEFINE, (;), A, B, C, D, E, F);

#define STEP_PTR(s) &s
#define STEP_PTR_ARRAY_DEFINE(n, ...)                                          \
  struct step *n[] = {FOR_EACH(STEP_PTR, (, ), __VA_ARGS__)}

// Note that dispenses on the top row involve lateral movements before home.
// This helps nudge the payload into the basket before dropping down.
STEP_PTR_ARRAY_DEFINE(a_steps, move_A, disp_A, move_C, move_HOME);
STEP_PTR_ARRAY_DEFINE(b_steps, move_B, disp_B, move_C, move_HOME);
STEP_PTR_ARRAY_DEFINE(c_steps, move_C, disp_C, move_B, move_HOME);
STEP_PTR_ARRAY_DEFINE(d_steps, move_D, disp_D, move_HOME);
STEP_PTR_ARRAY_DEFINE(e_steps, move_E, disp_E, move_HOME);
STEP_PTR_ARRAY_DEFINE(f_steps, move_F, disp_F, move_E, move_HOME);

struct sequence {
  uint8_t num_steps;
  struct step **steps;
};

#define SEQUENCE_INIT(steps_arr)                                               \
  {.num_steps = ARRAY_SIZE(steps_arr), .steps = steps_arr}

struct sequence sequence_table[6] = {[VEND_ITEM_A] = SEQUENCE_INIT(a_steps),
                                     [VEND_ITEM_B] = SEQUENCE_INIT(b_steps),
                                     [VEND_ITEM_C] = SEQUENCE_INIT(c_steps),
                                     [VEND_ITEM_D] = SEQUENCE_INIT(d_steps),
                                     [VEND_ITEM_E] = SEQUENCE_INIT(e_steps),
                                     [VEND_ITEM_F] = SEQUENCE_INIT(f_steps)};
#define VEND_STEP_PAUSE_MS 500

// ---------------
// ---- State ----
// ---------------

atomic_t curr_req_item = ATOMIC_INIT(-1);
struct sequence *curr_sequence;
uint8_t curr_step_num = 0;

static int (*move_submit)(enum vend_target target);
static int (*dispense_submit)(enum vend_target target);
static void (*vend_step_success_cb)(void);
static void (*vend_done_cb)(void);

// ---------------------------------------------
// ---- Message Queue / Work thread defines ----
// ---------------------------------------------

#define VEND_MSGQ_MAX_MESSAGES 4
K_MSGQ_DEFINE(vend_msgq, sizeof(struct vend_event), VEND_MSGQ_MAX_MESSAGES, 1);

#define VEND_THREAD_STACK_SIZE 2048
#define VEND_THREAD_PRIORITY 4
K_KERNEL_STACK_DEFINE(vend_thread_stack, VEND_THREAD_STACK_SIZE);

static void vend_thread_fn(void *arg1, void *arg2, void *arg3);
static struct k_thread vend_thread;

#define REQ_ACK_MAX_WAIT_SECONDS 2
static bool awaiting_ack = false;

/*
  Helpers
*/

static void step_submit(struct step *s) {
  switch (s->type) {
  case STEP_TYPE_MOVE:
    move_submit(s->target);
    break;
  case STEP_TYPE_DISPENSE:
    dispense_submit(s->target);
    break;
  }
  awaiting_ack = true;
}

static bool get_current_step_type(enum step_type *s_type) {
  if (!curr_sequence || curr_step_num >= curr_sequence->num_steps) {
    return false;
  }

  *s_type = curr_sequence->steps[curr_step_num]->type;
  return true;
}

static void execute_current_step(void) {
  if (curr_req_item < 0) {
    // no item requested, ignore this event
    return;
  }

  // we've reached the end of the sequence
  if (curr_step_num >= curr_sequence->num_steps) {
    if (vend_done_cb) {
      vend_done_cb();
    }
    curr_req_item = -1;
    return;
  }

  struct step *curr_step = curr_sequence->steps[curr_step_num];
  step_submit(curr_step);
}

static void handle_new_item_request(enum vend_item item) {
  if (!is_valid_item(item)) {
    printk("Invalid vend item requested: %d\n", item);
    fault_set(FAULT_VEND_INVALID_ITEM_REQUEST);
    return;
  }

  atomic_set(&curr_req_item, item);
  curr_sequence = &sequence_table[curr_req_item];
  curr_step_num = 0;
  execute_current_step();
}

static void handle_cancel(void) {
  if (!curr_sequence) {
    return;
  }
  curr_step_num = curr_sequence->num_steps - 1;
  execute_current_step();
}

static void handle_ack_timeout(void) {
  enum step_type s_type;
  if (!get_current_step_type(&s_type)) {
    return; // do nothing
  }
  if (s_type == STEP_TYPE_MOVE) {
    fault_set(FAULT_GANTRY_NOT_RESPONDING);
  } else if (s_type == STEP_TYPE_DISPENSE) {
    fault_set(FAULT_DISPENSER_NOT_RESPONDING);
  }
}

static void handle_step_result_success(void) {
  enum step_type s_type;
  if (!get_current_step_type(&s_type)) {
    return; // do nothing
  }

  if (s_type == STEP_TYPE_DISPENSE) {
    k_msleep(VEND_STEP_PAUSE_MS);
  }
  // only notify on major steps, not inter-cubby moves
  if (s_type == STEP_TYPE_DISPENSE || curr_step_num == 0 ||
      curr_step_num == curr_sequence->num_steps - 1) {
    if (vend_step_success_cb) {
      vend_step_success_cb();
    }
  }

  curr_step_num++;
  execute_current_step();
}

static void handle_step_result_bad_arg(void) {
  enum step_type s_type;
  if (!get_current_step_type(&s_type)) {
    return; // do nothing
  }

  if (s_type == STEP_TYPE_MOVE) {
    fault_set(FAULT_GANTRY_BAD_ARG);
  } else if (s_type == STEP_TYPE_DISPENSE) {
    fault_set(FAULT_DISPENSER_BAD_ARG);
  }
}

static void handle_step_result_busy(void) {
  enum step_type s_type;
  if (!get_current_step_type(&s_type)) {
    return; // do nothing
  }

  if (s_type == STEP_TYPE_MOVE) {
    fault_set(FAULT_GANTRY_BUSY);
  } else if (s_type == STEP_TYPE_DISPENSE) {
    fault_set(FAULT_DISPENSER_BUSY);
  }
}

static void handle_timeout_reported(void) {
  enum step_type s_type;
  if (!get_current_step_type(&s_type)) {
    return; // do nothing
  }

  if (s_type == STEP_TYPE_DISPENSE) {
    fault_set(FAULT_DISPENSER_TIMEOUT_REPORTED);
  } else if (s_type == STEP_TYPE_MOVE) {
    fault_set(FAULT_GANTRY_TIMEOUT_REPORTED);
  }
}

static void handle_io_err(void) {
  enum step_type s_type;
  if (!get_current_step_type(&s_type)) {
    return; // do nothing
  }

  if (s_type == STEP_TYPE_MOVE) {
    fault_set(FAULT_GANTRY_IO_ERROR);
  } else if (s_type == STEP_TYPE_DISPENSE) {
    fault_set(FAULT_DISPENSER_IO_ERROR);
  }
}

static void vend_thread_fn(void *arg1, void *arg2, void *arg3) {
  ARG_UNUSED(arg1);
  ARG_UNUSED(arg2);
  ARG_UNUSED(arg3);

  struct vend_event ev;
  k_timeout_t wait = K_FOREVER;

  while (1) {
    wait = awaiting_ack ? K_SECONDS(REQ_ACK_MAX_WAIT_SECONDS) : K_FOREVER;
    if (k_msgq_get(&vend_msgq, &ev, wait) != 0) {
      handle_ack_timeout();
      continue;
    }

    switch (ev.type) {
    case VEND_EV_ITEM_REQUESTED:
      handle_new_item_request(ev.payload);
      break;
    case VEND_EV_CANCEL_REQUESTED:
      awaiting_ack = false;
      handle_cancel();
      break;
    case VEND_EV_RETRY_REQUESTED:
      execute_current_step();
      break;
    case VEND_EV_STEP_REQUEST_ACKED:
      awaiting_ack = false;
      break;
    case VEND_EV_STEP_RESULT_SUCCESS:
      handle_step_result_success();
      break;
    case VEND_EV_STEP_RESULT_BAD_ARG:
      awaiting_ack = false;
      handle_step_result_bad_arg();
      break;
    case VEND_EV_STEP_RESULT_BUSY:
      awaiting_ack = false;
      handle_step_result_busy();
      break;
    case VEND_EV_STEP_RESULT_TIMEOUT_REPORTED:
      handle_timeout_reported();
      break;
    case VEND_EV_STEP_RESULT_IO_ERR:
      handle_io_err();
      break;
    default:
      break;
    }
  }
}

/*
  Public API
*/

int vend_init(struct vend_config *config) {
  if (!config->move_submit || !config->dispense_submit) {
    return -EINVAL;
  }
  move_submit = config->move_submit;
  dispense_submit = config->dispense_submit;
  vend_step_success_cb = config->vend_step_success_cb;
  vend_done_cb = config->vend_done_cb;

  k_tid_t id = k_thread_create(&vend_thread, vend_thread_stack,
                               VEND_THREAD_STACK_SIZE, vend_thread_fn, NULL,
                               NULL, NULL, VEND_THREAD_PRIORITY, 0, K_NO_WAIT);

  k_thread_name_set(id, "vend");
  return 0;
};

int vend_post(struct vend_event *ev) {
  return k_msgq_put(&vend_msgq, ev, K_NO_WAIT);
};
