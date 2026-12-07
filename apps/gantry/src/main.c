#include "can_protocol.h"
#include "gantry.h"
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/led.h>
#include <zephyr/kernel.h>

static const struct led_dt_spec led = LED_DT_SPEC_GET(DT_ALIAS(led0));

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
      .id = CAN_ID_GANTRY_RESP,
      .dlc = 1,
      .data = {can_res},
  };

  can_send(can_dev, &frame, K_NO_WAIT, tx_irq_callback, "Gantry response");
}
// Note: this depends on both enums listing A -> F sequentially + home after
// that. with the can enum A val starting at 1, and cubby enum at 0
static inline enum gantry_pos can_target_to_gantry_pos(enum can_target ct) {
  return is_valid_gantry_pos(ct) ? (enum gantry_pos)ct - 1 : -EINVAL;
}

static void gantry_done_cb(int err) {
  enum can_result res = can_result_from_errno(err);
  respond(res);
}

static void rx_cb(const struct device *dev, struct can_frame *frame,
                  void *arg) {

  if (frame->dlc != 1U) {
    printk("Wrong data length: %u\n", frame->dlc);
    respond(CAN_RES_BAD_ARG);
    return;
  }

  enum can_target raw_t = frame->data[0];
  enum gantry_pos pos = can_target_to_gantry_pos(raw_t);
  if (pos < 0) {
    respond(CAN_RES_BAD_ARG);
    return;
  }

  if (gantry_work_submit(pos, gantry_done_cb) != 0) {
    respond(CAN_RES_BUSY);
    return;
  }

  // gantry_done_cb handles other responses after dispensing result completes.
  return;
}

int main(void) {
  int ret;
  ret = gantry_init();
  if (ret != 0) {
    printk("Failed to init gantry: %d\n", ret);
    return ret;
  }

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
      .id = CAN_ID_GANTRY_CMD,
      .mask = CAN_MASK_CLASS_AND_NODE,
  };

  int filter_id = can_add_rx_filter(can_dev, &rx_cb, NULL, &filter);
  if (filter_id < 0) {
    printk("Unable to add rx filter [%d]\n", filter_id);
    return 0;
  }

  // can rx_cb logic runs in an ISR.
  // gantry work queue thread handles async gantry move action.
  // therefore, safe to exit the main thread after setup.
  return 0;
};
