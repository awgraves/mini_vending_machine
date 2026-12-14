#pragma once

#include <stdbool.h>
#include <zephyr/kernel.h>

/*
  Using standard 11-bit CAN message IDs.

  Choosing the following ID structure:
  MSB->LSB: [3 bit class] [4 bit node] [4 bit RESERVED]

  Lowest value ID on the bus always wins arbitration.
  Therefore, lower numbered classes / nodes are prioritized.
*/
#define CAN_MASK_NODE (0xF0)
#define CAN_MASK_NODE_SHIFT 4
#define CAN_MAKE_ID(cls, node) (((cls) << 8) | ((node) << CAN_MASK_NODE_SHIFT))
#define CAN_MASK_CLASS (0x700) // 3 most significant bits
#define CAN_MASK_CLASS_AND_NODE (0x7F0) // 7 most significant bits

enum can_class {
  CAN_CLASS_CMD = 0,
  CAN_CLASS_RESP = 1,
};

enum can_node {
  CAN_NODE_CONTROLLER = 0,
  CAN_NODE_GANTRY = 1,
  CAN_NODE_DISPENSER = 2
};

// Gantry Frames
#define CAN_ID_GANTRY_CMD CAN_MAKE_ID(CAN_CLASS_CMD, CAN_NODE_GANTRY)
#define CAN_ID_GANTRY_RESP CAN_MAKE_ID(CAN_CLASS_RESP, CAN_NODE_GANTRY)
// Dispenser Frames
#define CAN_ID_DISPENSE_CMD CAN_MAKE_ID(CAN_CLASS_CMD, CAN_NODE_DISPENSER)
#define CAN_ID_DISPENSE_RESP CAN_MAKE_ID(CAN_CLASS_RESP, CAN_NODE_DISPENSER)

enum can_result {
  // immediate responses before work
  CAN_RES_ACK,
  CAN_RES_BAD_ARG,
  CAN_RES_BUSY,
  // post-work results
  CAN_RES_SUCCESS,
  CAN_RES_TIMEOUT,
  CAN_RES_ERR_IO,
};

static inline enum can_result can_result_from_errno(int err){
  switch(err){
    case 0: return CAN_RES_SUCCESS;
    case -EINVAL: return CAN_RES_BAD_ARG;
    case -EBUSY: return CAN_RES_BUSY;
    case -ETIMEDOUT: return CAN_RES_TIMEOUT;
    case -EIO: return CAN_RES_ERR_IO;
    default: return CAN_RES_ERR_IO;
  }
}

enum can_target {
  CAN_TARGET_A = 1, // starting at 1 as precaution against zeroed payloads (if something breaks)
  CAN_TARGET_B,
  CAN_TARGET_C,
  CAN_TARGET_D,
  CAN_TARGET_E,
  CAN_TARGET_F,
  CAN_TARGET_HOME // gantry only
};

static inline bool is_valid_cubby(enum can_target ct) { return ct >= CAN_TARGET_A && ct <= CAN_TARGET_F;}
static inline bool is_valid_gantry_pos(enum can_target ct) { return ct >= CAN_TARGET_A && ct <= CAN_TARGET_HOME;}
