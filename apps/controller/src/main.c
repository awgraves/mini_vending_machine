#include "can_protocol.h"
#include "ledstrip.h"
#include "ui.h"
#include "vend.h"
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>

#define RX_THREAD_STACK_SIZE 1024
#define RX_THREAD_PRIORITY 2

const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

K_THREAD_STACK_DEFINE(rx_thread_stack, RX_THREAD_STACK_SIZE);

CAN_MSGQ_DEFINE(controller_can_msgq, 10);

struct k_thread rx_thread_data;

void tx_irq_callback(const struct device *dev, int error, void *arg) {
  char *sender = (char *)arg;

  ARG_UNUSED(dev);

  if (error != 0) {
    printk("Callback! error-code: %d\nSender: %s\n", error, sender);
  }
}

void rx_thread(void *arg1, void *arg2, void *arg3) {
  ARG_UNUSED(arg1);
  ARG_UNUSED(arg2);
  ARG_UNUSED(arg3);

  struct can_frame frame;
  enum can_result can_res;

  struct vend_event ev;

  while (1) {
    k_msgq_get(&controller_can_msgq, &frame, K_FOREVER);

    if (frame.dlc != 1U) {
      printk("Wrong data length: %u\n", frame.dlc);
      continue;
    }

    printk("got a can response\n");
    enum can_node n = ((frame.id & CAN_MASK_NODE) >> CAN_MASK_NODE_SHIFT);

    can_res = frame.data[0];

    // TODO: better logic here
    if (can_res == CAN_RES_OK) {
      ev.type = VEND_EV_STEP_RESULT_OK;
      if (n == CAN_NODE_GANTRY) {
        ev.payload = STEP_TYPE_MOVE;
      } else if (n == CAN_NODE_DISPENSER) {
        ev.payload = STEP_TYPE_DISPENSE;
      }
      printk("posting success\n");
      vend_post(&ev);
      continue;
    }
    if (can_res == CAN_RES_TIMEOUT) {
      ev.type = VEND_EV_STEP_RESULT_TIMEOUT;
      printk("posting failure\n");
      vend_post(&ev);
      continue;
    }
  }
}

int canbus_move_send(enum vend_target target) {
  struct can_frame f = {
      .id = CAN_ID_GANTRY_CMD,
      .dlc = 1,
      .data = {target + 1}, // TODO: better conversion
  };

  return can_send(can_dev, &f, K_NO_WAIT, NULL, NULL);
}

int canbus_dispense_send(enum vend_target target) {
  struct can_frame f = {
      .id = CAN_ID_DISPENSE_CMD,
      .dlc = 1,
      .data = {target + 1}, // TODO: better conversion
  };

  return can_send(can_dev, &f, K_NO_WAIT, NULL, NULL);
}

void vend_done_cb(void) { ui_notify(UI_EV_GO_HOME); }

int main(void) {
  int ret = ledstrip_init();
  if (ret != 0) {
    printk("Led strip ctrl failed with code %d\n", ret);
    // ok to proceed anyway
  }
  ledstrip_set_mode(LED_MODE_PHASE_EFFECT);

  ret = ui_init();
  if (ret != 0) {
    printk("Display not ready\n");
    return ret;
  }

  struct vend_config conf = {
      .dispense_submit = canbus_dispense_send,
      .move_submit = canbus_move_send,
      .vend_done_cb = vend_done_cb,
  };

  ret = vend_init(&conf);
  if (ret != 0) {
    printk("Vend logic failed to init: %d\n", ret);
    return ret;
  }

  if (!device_is_ready(can_dev)) {
    printk("CAN: Device %s not ready.\n", can_dev->name);
    return -ENODEV;
  }

  ret = can_set_mode(can_dev, CAN_MODE_NORMAL);
  if (ret != 0) {
    printk("Error setting CAN mode [%d]\n", ret);
    return 0;
  }

  ret = can_start(can_dev);
  if (ret != 0) {
    printk("Error starting CAN controller [%d]\n", ret);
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
      return 0;
    }
  }

  k_tid_t rx_tid = k_thread_create(
      &rx_thread_data, rx_thread_stack, K_THREAD_STACK_SIZEOF(rx_thread_stack),
      rx_thread, NULL, NULL, NULL, RX_THREAD_PRIORITY, 0, K_NO_WAIT);
  if (!rx_tid) {
    printk("ERROR spawning rx thread\n");
  }

  // safe to exit main
  printk("done setup\n");

  return 0;
}
