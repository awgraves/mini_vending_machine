#pragma once
#include <zephyr/kernel.h>

#define FAULT_LIST(X) \
  X(FAULT_VEND_INIT_FAILED, SEVERITY_FATAL, "Vend logic failed to init.", "Serial debugging required."), \
  X(FAULT_CAN_INIT_FAILED, SEVERITY_FATAL, "CAN initialization failed on controller node.", "Serial debugging required."), \
  X(FAULT_CAN_THREAD_INIT_FAILED, SEVERITY_FATAL, "CAN thread init failed on controller.", "Serial debugging required."), \
  X(FAULT_GANTRY_TIMEOUT, SEVERITY_ERROR, "Gantry move timed out!", "Clear any obstacles and ensure motor cables are properly connected."), \
  X(FAULT_DISPENSE_TIMEOUT, SEVERITY_WARN, "Dispense timed out!", "Check this cubby's rear cable connection or restock if empty."),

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
  Fault get/set/clear functions are ISR and thread safe
*/

void fault_set(enum fault_id);

// fault_get may return a null pointer if no fault currently set 
const struct fault *fault_get(void);

void fault_clear(void);

