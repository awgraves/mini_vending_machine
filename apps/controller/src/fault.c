#include "fault.h"

#define FAULT_ENTRY(fid, severity, desc, hint_txt)                             \
  [fid] = {.id = fid, .level = severity, .description = desc, .hint = hint_txt}

static const struct fault fault_lut[] = {
#define X(fid, sev, desc, hint) FAULT_ENTRY(fid, sev, desc, hint)
    FAULT_LIST(X)
#undef X
};

BUILD_ASSERT(ARRAY_SIZE(fault_lut) == NUM_FAULT_IDS);

static atomic_ptr_t curr_fault = ATOMIC_PTR_INIT(NULL);
static fault_notify_cb_t notify_cb;

/*
  Public API
*/

void fault_set_notify_cb(fault_notify_cb_t cb) { notify_cb = cb; }

void fault_set(enum fault_id id) {
  const struct fault *f = &fault_lut[id];
  if (!atomic_ptr_cas(&curr_fault, NULL, (void *)f)) {
    // a fault was already latched, so ignore
    return;
  }

  if (notify_cb) {
    notify_cb(f);
  }
}

// fault_get may return a null pointer if no fault currently set
const struct fault *fault_get(void) { return atomic_ptr_get(&curr_fault); }

void fault_clear(void) { atomic_ptr_clear(&curr_fault); };
