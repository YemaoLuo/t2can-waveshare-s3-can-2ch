#pragma once
#include <stdint.h>

// NAG TURN-SIGNAL PAUSE (pure logic)
//
// Steering-torque NAG must never inject while a turn signal is active: an
// injected torque during an AP lane change makes AP disengage. The pause ends
// as soon as the indicator is off again, so NAG resumes on the next frame.
//
// Sources:
//  * 0x3F5 VCFRONT_lighting byte0: VCFRONT_indicatorLeftRequest (bits 0..1),
//    VCFRONT_indicatorRightRequest (bits 2..3) and VCFRONT_hazardLightRequest
//    (bits 4..7). Indicator values: 0 = TURN_SIGNAL_OFF,
//    1 = TURN_SIGNAL_ACTIVE_LOW, 2 = TURN_SIGNAL_ACTIVE_HIGH, 3 = invalid.
//  * 0x249 SCCM_leftStalk turn field: 0 = IDLE, 9 = SNA, 1..8 = stalk
//    positions.
//
// The indicator request can alternate between ACTIVE_LOW and ACTIVE_HIGH over
// the blink cycle, so a pause is held for a short release window after the
// last active observation instead of dropping on the first idle frame.
//
// No Arduino, NVS or CAN dependency: this header is exercised from host tests.

static constexpr uint16_t NAG_TURN_INDICATOR_ID_PURE = 0x3F5u;
static constexpr uint8_t NAG_TURN_INDICATOR_DLC_PURE = 8u;
static constexpr uint8_t NAG_TURN_STALK_SNA_PURE = 9u;
static constexpr uint32_t NAG_TURN_SIGNAL_RELEASE_MS_PURE = 400u;

struct NagTurnSignalStatePure {
  bool seen;        // an indicator or stalk frame has been observed
  bool active;      // the last decoded observation was an active turn signal
  bool latched;     // at least one active observation has been seen
  uint32_t lastMs;  // timestamp of the last active observation
};

static inline void nagTurnSignalResetPure(NagTurnSignalStatePure &s) {
  s.seen = false;
  s.active = false;
  s.latched = false;
  s.lastMs = 0;
}

// Returns false when the payload cannot be decoded as an indicator request, so
// an unrelated frame sharing the ID can never pause NAG.
static inline bool nagTurnIndicatorActivePure(const uint8_t *data, uint8_t dlc,
                                              bool &activeOut) {
  if (!data || dlc < NAG_TURN_INDICATOR_DLC_PURE) return false;
  const uint8_t left = data[0] & 0x03u;
  const uint8_t right = (uint8_t)((data[0] >> 2) & 0x03u);
  if (left > 2u || right > 2u) return false;
  // Bits 4..7 are VCFRONT_hazardLightRequest; hazards blink both indicators.
  const uint8_t hazard = (uint8_t)((data[0] >> 4) & 0x0Fu);
  activeOut = (left != 0u) || (right != 0u) || (hazard != 0u);
  return true;
}

static inline bool nagTurnStalkActivePure(uint8_t stalkTurn) {
  return stalkTurn != 0u && stalkTurn != NAG_TURN_STALK_SNA_PURE;
}

static inline void nagTurnSignalObservePure(NagTurnSignalStatePure &s,
                                            bool active, uint32_t now) {
  s.seen = true;
  s.active = active;
  if (active) {
    s.latched = true;
    s.lastMs = now;
  }
}

// Blocks while the last active observation is still inside the release window.
// An idle frame inside that window does not release the pause, so a blink gap
// cannot let a torque through mid lane change. A source that never reported an
// active signal, or that stopped arriving, never blocks NAG.
static inline bool nagTurnSignalBlocksPure(const NagTurnSignalStatePure &s,
                                           uint32_t now) {
  return s.latched &&
         (uint32_t)(now - s.lastMs) <= NAG_TURN_SIGNAL_RELEASE_MS_PURE;
}
