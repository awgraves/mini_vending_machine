#include "can_protocol.h"
#include "dispenser.h"
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/led.h>
#include <zephyr/kernel.h>

const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

void tx_irq_callback(const struct device *dev, int error, void *arg) {
  char *sender = (char *)arg;

  ARG_UNUSED(dev);

  if (error != 0) {
    printk("Can tx failed! error-code: %d\nSender: %s\n", error, sender);
  }
}

void respond(enum can_result can_res) {
  struct can_frame frame = {
      .flags = 0,
      .id = CAN_ID_DISPENSE_RESP,
      .dlc = 1,
      .data = {can_res},
  };

  can_send(can_dev, &frame, K_NO_WAIT, tx_irq_callback, "Dispense response");
}

void dispense_done_cb(enum dispenser_result res) {
  enum can_result can_res;

  switch (res) {
  case DISPENSER_OK:
    can_res = CAN_RES_OK;
    break;
  case DISPENSER_ERR_TIMEOUT:
    can_res = CAN_RES_TIMEOUT;
    break;
  default:
    // unreachable
    can_res = CAN_RES_ERR;
    break;
  }

  respond(can_res);
}

void rx_cb(const struct device *dev, struct can_frame *frame, void *arg) {

  if (frame->dlc != 1U) {
    printk("Wrong data length: %u\n", frame->dlc);
    // ignore this frame
    return;
  }

  enum can_target raw_t = frame->data[0];
  enum cubby_id cubby;
  switch (raw_t) {
  case CAN_TARGET_A:
    cubby = CUBBY_A;
    break;
  case CAN_TARGET_B:
    cubby = CUBBY_B;
    break;
  case CAN_TARGET_C:
    cubby = CUBBY_C;
    break;
  case CAN_TARGET_D:
    cubby = CUBBY_D;
    break;
  case CAN_TARGET_E:
    cubby = CUBBY_E;
    break;
  case CAN_TARGET_F:
    cubby = CUBBY_F;
    break;
  default:
    respond(CAN_RES_BAD_ARG);
    return;
  }

  if (dispenser_work_submit(cubby, dispense_done_cb) != 0) {
    respond(CAN_RES_BUSY);
    return;
  }

  // dispense_done_cb handles other responses after dispensing result completes.
  return;
}

int main(void) {
  int ret = 0;

  ret = dispenser_init();
  if (ret != 0) {
    printk("Error initializing dispenser.\n");
    return -ENODEV;
  };

  if (!device_is_ready(can_dev)) {
    printk("CAN: Device %s not ready.\n", can_dev->name);
    return -ENODEV;
  }

  ret = can_set_mode(can_dev, CAN_MODE_NORMAL);
  if (ret != 0) {
    printk("Error setting CAN mode [%d]\n", ret);
    return ret;
  }

  ret = can_start(can_dev);
  if (ret != 0) {
    printk("Error starting CAN controller [%d]\n", ret);
    return ret;
  }

  const struct can_filter filter = {
      .flags = 0U,
      .id = CAN_ID_DISPENSE_CMD,
      .mask = CAN_MASK_CLASS_AND_NODE,
  };

  int filter_id = can_add_rx_filter(can_dev, &rx_cb, NULL, &filter);
  if (filter_id < 0) {
    printk("Unable to add rx filter [%d]\n", filter_id);
    return 0;
  }

  // can rx_cb logic runs in an ISR.
  // dispense work queue thread handles async dispensing action.
  // therefore, safe to exit the main thread after setup.
  return 0;
}
