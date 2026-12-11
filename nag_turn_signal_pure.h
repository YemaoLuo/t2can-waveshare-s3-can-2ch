#pragma once
#include <stdint.h>

// NAG TURN-SIGNAL WAIT (pure logic)
//
// Steering-torque NAG waits while the driver holds the turn stalk: an injected
// torque during a driver-initiated lane change makes AP disengage.
//
// Source:
//  * 0x249 SCCM_leftStalk turn field: 0 = IDLE, 9 = SNA, 1..8 = stalk
//    positions.
//
// Only the physical stalk is observed, so an indicator the vehicle raises for an
// automatic lane change never pauses NAG. The stalk stays in position for the
// whole indication, so the wait ends on the first idle stalk frame and NAG
// resumes immediately when the signal ends. A source that stopped arriving
// releases the wait after the stale window, so a silent bus cannot hold NAG off
// forever.
//
// No Arduino, NVS or CAN dependency.

static constexpr uint8_t NAG_TURN_STALK_SNA_PURE = 9u;
static constexpr uint32_t NAG_TURN_STALK_STALE_MS_PURE = 1000u;

struct NagTurnSignalStatePure {
  bool active;      // the last decoded stalk observation was a turn signal
  uint32_t lastMs;  // timestamp of the last stalk observation
};

static inline bool nagTurnStalkActivePure(uint8_t stalkTurn) {
  return stalkTurn != 0u && stalkTurn != NAG_TURN_STALK_SNA_PURE;
}

static inline void nagTurnSignalObservePure(NagTurnSignalStatePure &s,
                                            uint8_t stalkTurn, uint32_t now) {
  s.active = nagTurnStalkActivePure(stalkTurn);
  s.lastMs = now;
}

static inline bool nagTurnSignalBlocksPure(const NagTurnSignalStatePure &s,
                                           uint32_t now) {
  return s.active &&
         (uint32_t)(now - s.lastMs) <= NAG_TURN_STALK_STALE_MS_PURE;
}
