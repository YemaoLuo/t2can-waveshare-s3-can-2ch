#pragma once
#include <stdint.h>

// NAG TURN-SIGNAL HOLD (pure logic)
//
// In AP (auto steer) an injected steering torque while the driver has a turn
// signal on makes AP disengage mid lane change, so Mode H must stop injecting
// the instant the indicator goes on and resume the instant it goes off.
//
// The hold is a Mode H WAIT state, not a gate reset: the event session stays
// alive, so torque resumes on the first frame after the indicator clears
// instead of waiting out a fresh idle window.
//
// NOA/EAP (DAS state 5) keeps standard Mode H with no hold at all: the lane
// change there is automatic and the car still expects NAG to be present.
//
// Sources:
//  * 0x3F5 VCFRONT_lighting byte0: VCFRONT_indicatorLeftRequest (bits 0..1),
//    VCFRONT_indicatorRightRequest (bits 2..3) and VCFRONT_hazardLightRequest
//    (bits 4..7). Indicator values: 0 = TURN_SIGNAL_OFF,
//    1 = TURN_SIGNAL_ACTIVE_LOW, 2 = TURN_SIGNAL_ACTIVE_HIGH, 3 = invalid.
//  * 0x249 SCCM_leftStalk turn field: 0 = IDLE, 9 = SNA, 1..8 = stalk
//    positions.
//
// Both requests stay asserted for the whole blink cycle (ACTIVE_LOW and
// ACTIVE_HIGH are both "on"), so no release window is needed: the pause ends
// on the first observed idle frame. A source that stops arriving releases the
// hold after a short staleness window instead of blocking forever.
//
// No Arduino, NVS or CAN dependency: this header is exercised from host tests.

static constexpr uint16_t NAG_TURN_INDICATOR_ID_PURE = 0x3F5u;
static constexpr uint8_t NAG_TURN_INDICATOR_DLC_PURE = 8u;
static constexpr uint8_t NAG_TURN_STALK_SNA_PURE = 9u;
// A source that stopped arriving must not hold torque off forever.
static constexpr uint32_t NAG_TURN_SIGNAL_STALE_MS_PURE = 1000u;

struct NagTurnSignalStatePure {
  bool indicatorSeen;      // a decodable 0x3F5 frame has been observed
  bool indicatorActive;    // the last decoded 0x3F5 requested a turn signal
  uint32_t indicatorLastMs;
  bool stalkSeen;          // a 0x249 turn field has been observed
  bool stalkActive;        // the last observed stalk field is not IDLE/SNA
  uint32_t stalkLastMs;
};

static inline void nagTurnSignalResetPure(NagTurnSignalStatePure &s) {
  s = NagTurnSignalStatePure{};
}

// Returns false when the payload cannot be decoded as an indicator request, so
// an unrelated frame sharing the ID can never hold NAG.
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

static inline void nagTurnSignalObserveIndicatorPure(NagTurnSignalStatePure &s,
                                                     bool active, uint32_t now) {
  s.indicatorSeen = true;
  s.indicatorActive = active;
  s.indicatorLastMs = now;
}

static inline void nagTurnSignalObserveStalkPure(NagTurnSignalStatePure &s,
                                                 uint8_t stalkTurn, uint32_t now) {
  s.stalkSeen = true;
  s.stalkActive = nagTurnStalkActivePure(stalkTurn);
  s.stalkLastMs = now;
}

static inline bool nagTurnSignalSourceActivePure(bool seen, bool active,
                                                 uint32_t lastMs, uint32_t now) {
  return seen && active && (uint32_t)(now - lastMs) <= NAG_TURN_SIGNAL_STALE_MS_PURE;
}

// True while either source still requests a turn signal. Immediate on both
// edges: no release window delays the resume, and a source that never reported
// an active signal never holds NAG.
static inline bool nagTurnSignalActivePure(const NagTurnSignalStatePure &s,
                                           uint32_t now) {
  return nagTurnSignalSourceActivePure(s.indicatorSeen, s.indicatorActive,
                                       s.indicatorLastMs, now) ||
         nagTurnSignalSourceActivePure(s.stalkSeen, s.stalkActive,
                                       s.stalkLastMs, now);
}
