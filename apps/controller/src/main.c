#include "can_protocol.h"
#include "fault.h"
#include "ledstrip.h"
#include "ui.h"
#include "vend.h"
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>

// -----------------------
// ---- CAN TX and RX ----
// -----------------------

#define RX_THREAD_STACK_SIZE 1024
#define RX_THREAD_PRIORITY 2

const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

K_KERNEL_STACK_DEFINE(rx_thread_stack, RX_THREAD_STACK_SIZE);

CAN_MSGQ_DEFINE(controller_can_msgq, 10);

struct k_thread rx_thread_data;

static void tx_irq_callback(const struct device *dev, int error, void *arg) {
  ARG_UNUSED(dev);
  if (error != 0) {
    printk("CAN tx failed. Error code: %d\n", error);
    if (error == -EBUSY) {
      // vend logic is sequential (call and response)
      // so in theory, losing arbitration should never happen.
      // regardless, handling this as a separate potential edge case.
      fault_set(FAULT_CAN_LOST_ARBITRATION);
    } else {
      fault_set(FAULT_CAN_TX_FAILED);
    }
  }
}

static bool build_vend_event_from_can_frame(struct vend_event *ev,
                                            struct can_frame *frame) {

  enum can_result can_res = frame->data[0];
  switch (can_res) {
  case CAN_RES_ACK:
    ev->type = VEND_EV_STEP_REQUEST_ACKED;
    break;
  case CAN_RES_SUCCESS:
    ev->type = VEND_EV_STEP_RESULT_SUCCESS;
    break;
  case CAN_RES_BAD_ARG:
    ev->type = VEND_EV_STEP_RESULT_BAD_ARG;
    break;
  case CAN_RES_BUSY:
    ev->type = VEND_EV_STEP_RESULT_BUSY;
    break;
  case CAN_RES_TIMEOUT:
    ev->type = VEND_EV_STEP_RESULT_TIMEOUT_REPORTED;
    break;
  case CAN_RES_ERR_IO:
    ev->type = VEND_EV_STEP_RESULT_IO_ERR;
    break;
  default:
    return false; // unknown or invalid response type
  }

  return true;
}

static void rx_thread(void *arg1, void *arg2, void *arg3) {
  ARG_UNUSED(arg1);
  ARG_UNUSED(arg2);
  ARG_UNUSED(arg3);

  struct can_frame frame;
  struct vend_event ev;

  while (1) {
    k_msgq_get(&controller_can_msgq, &frame, K_FOREVER);

    if (frame.dlc != 1U) {
      printk("Wrong data length: %u\n", frame.dlc);
      continue;
    }

    printk("got a can response\n");

    if (build_vend_event_from_can_frame(&ev, &frame)) {
      vend_post(&ev);
      printk("posting an event to vend logic\n");
    }
  }
}

// ------------------------
// ---- Vend CMD Sends ----
// ------------------------

static inline enum can_target can_target_from_vend_target(enum vend_target vt) {
  // relies on can_targets following same sequential enum ordering as
  // vend_targets, just offset by 1
  return (enum can_target)vt + 1;
}

static int canbus_move_send(enum vend_target target) {
  struct can_frame f = {
      .id = CAN_ID_GANTRY_CMD,
      .dlc = 1,
      .data = {can_target_from_vend_target(target)},
  };

  return can_send(can_dev, &f, K_NO_WAIT, tx_irq_callback, NULL);
}

static int canbus_dispense_send(enum vend_target target) {
  struct can_frame f = {
      .id = CAN_ID_DISPENSE_CMD,
      .dlc = 1,
      .data = {can_target_from_vend_target(target)},
  };

  return can_send(can_dev, &f, K_NO_WAIT, tx_irq_callback, NULL);
}

// ----------------------------------------------
// ---- Vend / Fault State Machine Callbacks ----
// ----------------------------------------------

static void vend_done_cb(void) { ui_notify(UI_EV_VEND_DONE); }
static void vend_step_success_cb(void) { ui_notify(UI_EV_STEP_SUCCESS); }

static void fault_notify_cb(void) { ui_notify(UI_EV_FAULT); };

/*
  Main
*/

int main(void) {
  int ret = ledstrip_init();
  if (ret != 0) {
    printk("Led strip ctrl failed with code %d\n", ret);
    // ok to proceed anyway
  }

  ret = ui_init();
  if (ret != 0) {
    printk("Display not ready\n");
    return ret;
  }

  fault_set_notify_cb(fault_notify_cb);

  struct vend_config conf = {
      .dispense_submit = canbus_dispense_send,
      .move_submit = canbus_move_send,
      .vend_step_success_cb = vend_step_success_cb,
      .vend_done_cb = vend_done_cb,
  };

  ret = vend_init(&conf);
  if (ret != 0) {
    printk("Vend logic failed to init: %d\n", ret);
    fault_set(FAULT_VEND_INIT_FAILED);
    return ret;
  }

  if (!device_is_ready(can_dev)) {
    printk("CAN: Device %s not ready.\n", can_dev->name);
    fault_set(FAULT_CAN_INIT_FAILED);
    return -ENODEV;
  }

  ret = can_set_mode(
      can_dev, CAN_MODE_ONE_SHOT); // oneshot prevents autoretries,
                                   // allows errors to be caught and reported
  if (ret != 0) {
    printk("Error setting CAN mode [%d]\n", ret);
    fault_set(FAULT_CAN_INIT_FAILED);
    return 0;
  }

  ret = can_start(can_dev);
  if (ret != 0) {
    printk("Error starting CAN controller [%d]\n", ret);
    fault_set(FAULT_CAN_INIT_FAILED);
    return 0;
  }

  const struct can_filter gantry_resp_filter = {
      .flags = 0U,
      .id = CAN_ID_GANTRY_RESP,
      .mask = CAN_MASK_CLASS_AND_NODE,
  };
  const struct can_filter dispsen_resp_filter = {
      .flags = 0U,
      .id = CAN_ID_DISPENSE_RESP,
      .mask = CAN_MASK_CLASS_AND_NODE,
  };

  const struct can_filter *filters[] = {&gantry_resp_filter,
                                        &dispsen_resp_filter};

  for (int i = 0; i < ARRAY_SIZE(filters); i++) {
    int filter_id =
        can_add_rx_filter_msgq(can_dev, &controller_can_msgq, filters[i]);
    if (filter_id < 0) {
      printk("Unable to add rx filter [%d]\n", filter_id);
      fault_set(FAULT_CAN_INIT_FAILED);
      return 0;
    }
  }

  k_tid_t rx_tid = k_thread_create(
      &rx_thread_data, rx_thread_stack, K_THREAD_STACK_SIZEOF(rx_thread_stack),
      rx_thread, NULL, NULL, NULL, RX_THREAD_PRIORITY, 0, K_NO_WAIT);
  if (!rx_tid) {
    printk("ERROR spawning rx thread\n");
    fault_set(FAULT_CAN_THREAD_INIT_FAILED);
    return 0;
  }
  k_thread_name_set(rx_tid, "CAN rx");

  // safe to exit main
  printk("done setup\n");

  return 0;
}
