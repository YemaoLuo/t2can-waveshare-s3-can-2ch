#pragma once
#include <stdint.h>
#include "runtime_gate_pure.h"

// AP SOFT-STALK LANE CHANGE (pure logic)
//
// On standard AP (auto steer) a lane change needs a full-detent stalk request.
// When this option is on, a light stalk tap is upgraded to a full-detent
// request immediately. NOA/EAP/FSD must never be affected: only DAS state 3
// (AUTOSTEER) qualifies. Model S/X and stalkless cars keep their own path.
//
// Stock SCCM_leftStalk turn values used here:
//   0 = IDLE, 2 = UP_1 (light right), 6 = DOWN_1 (light left),
//   4 = UP_2 (full right), 8 = DOWN_2 (full left), 9 = SNA.
// Only a fresh light tap arms the upgrade. Repeated frames while the stalk is
// held, and the mirrored frame on the second CAN bus, must not arm it twice.
// Returning to IDLE re-arms for the next tap.

static constexpr uint32_t SOFT_STALK_LC_DEBOUNCE_MS_PURE = 800u;

struct SoftStalkLaneChangeStatePure {
  uint8_t lastDir;       // direction of the last observed light tap
  uint32_t lastTriggerMs;
};

static inline void softStalkLaneChangeResetPure(SoftStalkLaneChangeStatePure &s) {
  s.lastDir = 0u;
  s.lastTriggerMs = 0u;
}

static inline uint8_t softStalkLaneChangeLightTurnDirPure(uint8_t turn) {
  if (turn == 6u) return 1u;   // STALK_DOWN_1 -> left
  if (turn == 2u) return 2u;   // STALK_UP_1   -> right
  return 0u;
}

// Returns true exactly once per light tap when all gates are open. The caller
// then arms a full-detent request on the existing stock-synchronised TX path.
static inline bool softStalkLaneChangeObservePure(
    SoftStalkLaneChangeStatePure &s, uint8_t turn, uint32_t now,
    bool featureEnabled, bool apLaneChangeEnabled, bool stalkSupported,
    bool dasValid, uint8_t dasState4, bool &newTapOut) {
  newTapOut = false;
  const uint8_t dir = softStalkLaneChangeLightTurnDirPure(turn);
  if (dir == 0u) {
    if (turn == 0u) s.lastDir = 0u;
    return false;
  }
  if (dir == s.lastDir) return false;
  s.lastDir = dir;
  if ((uint32_t)(now - s.lastTriggerMs) < SOFT_STALK_LC_DEBOUNCE_MS_PURE) return false;
  s.lastTriggerMs = now;
  newTapOut = true;
  if (!featureEnabled || !apLaneChangeEnabled || !stalkSupported) return false;
  // Strict autosteer only: NOA(5), EAP and FSD states are left untouched.
  return dasStateAutosteerPure(dasValid, dasState4);
}
