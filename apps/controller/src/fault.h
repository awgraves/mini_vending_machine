#pragma once
#include <zephyr/kernel.h>

#define FAULT_LIST(X) \
  X(FAULT_VEND_INIT_FAILED, SEVERITY_FATAL, "Vend logic failed to init.", "Serial debugging required."), \
  X(FAULT_CAN_INIT_FAILED, SEVERITY_FATAL, "CAN initialization failed on controller node.", "Serial debugging required."), \
  X(FAULT_CAN_THREAD_INIT_FAILED, SEVERITY_FATAL, "CAN thread init failed on controller.", "Serial debugging required."), \
  X(FAULT_CAN_TX_FAILED, SEVERITY_ERROR, "Controller failed to send over CAN.", "Ensure it is connected to the CAN bus."), \
  X(FAULT_CAN_LOST_ARBITRATION, SEVERITY_ERROR, "Controller lost arbitration on the CAN bus when attempting to send a frame.", "The vend logic should have been call and response.\n\nSerial debugging required."), \
  X(FAULT_GANTRY_BAD_ARG, SEVERITY_FATAL, "Gantry reported an invalid position request.", "Serial debugging required."), \
  X(FAULT_DISPENSER_BAD_ARG, SEVERITY_FATAL, "Dispenser reported an invalid dispense request.", "Serial debugging required."), \
  X(FAULT_GANTRY_BUSY, SEVERITY_ERROR, "Gantry reported it was still busy when it was requested to move.", "Serial debugging required."), \
  X(FAULT_DISPENSER_BUSY, SEVERITY_ERROR, "Dispenser reported it was still busy when it was requested to dispense.", "Serial debugging required."), \
  X(FAULT_GANTRY_TIMEOUT_REPORTED, SEVERITY_ERROR, "Gantry move timed out!", "Clear any obstacles and ensure motor cables are properly connected."), \
  X(FAULT_DISPENSER_TIMEOUT_REPORTED, SEVERITY_WARN, "An item may not have dispensed.", "Check this cubby's rear cable connection or restock if empty."), \
  X(FAULT_DISPENSER_IO_ERROR, SEVERITY_WARN, "Dispenser reported an IO error.", "The IR LED may not be working properly, or the motor may be broken."), \
  X(FAULT_GANTRY_IO_ERROR, SEVERITY_ERROR, "Gantry reported an IO error.", "Check the limit switch connections."), \
  X(FAULT_VEND_INVALID_ITEM_REQUEST, SEVERITY_FATAL, "Vend controller received unknown item ID.", "Serial debugging required."), \
  X(FAULT_GANTRY_NOT_RESPONDING, SEVERITY_ERROR, "Gantry failed to respond.", "Ensure its powered on and connected to the CAN bus."), \
  X(FAULT_DISPENSER_NOT_RESPONDING, SEVERITY_ERROR, "Dispenser failed to respond.", "Ensure its powered on and connected to the CAN bus."), \

enum fault_id {
  #define X(id, sev, desc, hint) id
  FAULT_LIST(X)
  #undef X
  NUM_FAULT_IDS
};

enum severity {
  SEVERITY_WARN, // can be dismissed (cancelled) or retried
  SEVERITY_ERROR, // recoverable with retry, no cancel allowed
  SEVERITY_FATAL, // no retry or cancel
};

struct fault {
  enum fault_id id;
  enum severity level;
  const char *description; // what is it?
  const char *hint; // what might be done to resolve?
};

typedef void (*fault_notify_cb_t)(const struct fault *f);

// fault_set_notify_cb is NOT thread safe
// (inteded to be called once from main thread during initialization logic)
void fault_set_notify_cb(fault_notify_cb_t cb);


/*
  Fault get/set/clear functions are ISR and thread safe,
  but only 1 fault can be set at time.
  Subsequent faults are ignored.
*/
void fault_set(enum fault_id);

// fault_get may return a null pointer if no fault currently set 
const struct fault *fault_get(void);

void fault_clear(void);

