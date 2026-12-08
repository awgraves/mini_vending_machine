#include "can_protocol.h"
#include "ledstrip.h"
#include "ui.h"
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
  char *ok_text = "ok";
  char *err_text = "ERR";
  char *res_text;

  while (1) {
    k_msgq_get(&controller_can_msgq, &frame, K_FOREVER);

    if (frame.dlc != 1U) {
      printk("Wrong data length: %u\n", frame.dlc);
      continue;
    }

    can_res = frame.data[0];
    res_text = can_res == CAN_RES_OK ? ok_text : err_text;

    printk("Result received: %s\n raw code: %u\n", res_text, can_res);
  }
}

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

  const struct can_filter filter = {
      .flags = 0U,
      .id = CAN_ID_DISPENSE_RESP,
      .mask = CAN_MASK_CLASS_AND_NODE,
  };

  int filter_id =
      can_add_rx_filter_msgq(can_dev, &controller_can_msgq, &filter);
  if (filter_id < 0) {
    printk("Unable to add rx filter [%d]\n", filter_id);
    return 0;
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
