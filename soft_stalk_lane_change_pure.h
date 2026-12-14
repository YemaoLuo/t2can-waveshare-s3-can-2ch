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
// The upgrade is transmitted as a short full-detent burst that rides on the
// live stock 0x249 stream. One single overlay frame is not enough when the
// physical stalk is still held in the light detent, because the real SCCM
// keeps publishing its own light-detent frames at 50 Hz.
static constexpr uint32_t SOFT_STALK_LC_BURST_MS_PURE = 200u;
// A real 0x249 on the bus makes the 0x3F5 indicator fallback redundant, and
// 0x3F5 cannot tell a light tap from a full detent (it would double count and
// would re-arm on a manual heavy press).
static constexpr uint32_t SOFT_STALK_LC_STALK_LIVE_MS_PURE = 1000u;

enum SoftStalkLcBlockPure : uint8_t {
  SOFT_LC_BLOCK_NONE = 0,
  SOFT_LC_BLOCK_FEATURE_OFF = 1,
  SOFT_LC_BLOCK_ALC_OFF = 2,
  SOFT_LC_BLOCK_UNSUPPORTED = 3,
  SOFT_LC_BLOCK_DAS = 4,
  SOFT_LC_BLOCK_TX = 5,
  SOFT_LC_BLOCK_NO_STOCK = 6
};

struct SoftStalkLaneChangeBurstPure {
  uint8_t dir;        // 1 = left, 2 = right, 0 = idle
  uint32_t untilMs;
};

struct SoftStalkLaneChangeStatePure {
  uint8_t lastDir;           // last observed 0x249 stalk direction
  uint8_t lastIndicatorDir;  // last unambiguous 0x3F5 indicator direction
  uint32_t lastTriggerMs;    // shared debounce across both input sources
};

static inline void softStalkLaneChangeResetPure(SoftStalkLaneChangeStatePure &s) {
  s.lastDir = 0u;
  s.lastIndicatorDir = 0u;
  s.lastTriggerMs = 0u;
}

static inline uint8_t softStalkLaneChangeLightTurnDirPure(uint8_t turn) {
  // YL captures use 6/2; Model S/X and some body-bus captures use 1/2.
  if (turn == 6u || turn == 1u) return 1u;   // left light tap
  if (turn == 2u) return 2u;                 // right light tap
  return 0u;
}

// Fallback input for Party+Chassis setups where the Body 0x249 stalk frame is
// not wired to either input. VCFRONT_lighting 0x3F5 is on Chassis CAN B and its
// indicator request is asserted for the whole blink cycle. Hazard (both sides)
// is ignored because it has no lane-change direction.
// Decode a complete indicator payload. dirOut is zero for a valid idle,
// hazard or simultaneous left+right frame. Invalid values return false and
// must not clear an existing edge latch.
static inline bool softStalkLaneChangeIndicatorDecodePure(const uint8_t *data,
                                                           uint8_t dlc,
                                                           uint8_t &dirOut) {
  dirOut = 0u;
  if (!data || dlc < 8u) return false;
  const uint8_t left = data[0] & 0x03u;
  const uint8_t right = (uint8_t)((data[0] >> 2) & 0x03u);
  const uint8_t hazard = (uint8_t)((data[0] >> 4) & 0x0Fu);
  if (left > 2u || right > 2u) return false;
  if (hazard != 0u || (left != 0u && right != 0u)) return true;
  if (left != 0u) { dirOut = 1u; return true; }
  if (right != 0u) { dirOut = 2u; return true; }
  return true;
}

static inline bool softStalkLaneChangeIndicatorDirPure(const uint8_t *data,
                                                       uint8_t dlc,
                                                       uint8_t &dirOut) {
  const bool valid = softStalkLaneChangeIndicatorDecodePure(data, dlc, dirOut);
  return valid && dirOut != 0u;
}

// AP covers both AUTOSTEER (3) and AUTOSTEER-RESTRICTED (4). NOA (5) and FSD
// (6) are deliberately excluded so their lane-change logic is untouched.
static inline bool softStalkLaneChangeDasAllowsPure(bool dasValid, uint8_t dasState4) {
  return dasValid && (dasState4 == 3u || dasState4 == 4u);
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
  // AP autosteer only: NOA(5), EAP and FSD states are left untouched.
  return softStalkLaneChangeDasAllowsPure(dasValid, dasState4);
}

// 0x3F5 remains asserted for the complete blink cycle, so only its first
// active frame after an idle/invalid/hazard interval is a tap. Its latch is
// independent from 0x249: an idle 0x249 frame while the indicator is still on
// must not re-arm the same blink. The two sources still share debounce.
static inline bool softStalkLaneChangeObserveIndicatorPure(
    SoftStalkLaneChangeStatePure &s, uint8_t dir, uint32_t now,
    bool featureEnabled, bool apLaneChangeEnabled, bool stalkSupported,
    bool dasValid, uint8_t dasState4, bool &newTapOut) {
  newTapOut = false;
  if (dir == 0u) {
    s.lastIndicatorDir = 0u;
    return false;
  }
  if (dir == s.lastIndicatorDir) return false;
  s.lastIndicatorDir = dir;
  if ((uint32_t)(now - s.lastTriggerMs) < SOFT_STALK_LC_DEBOUNCE_MS_PURE) return false;
  s.lastTriggerMs = now;
  newTapOut = true;
  if (!featureEnabled || !apLaneChangeEnabled || !stalkSupported) return false;
  return softStalkLaneChangeDasAllowsPure(dasValid, dasState4);
}

static inline uint8_t softStalkLaneChangeFullDetentDirPure(uint8_t turn) {
  if (turn == 8u) return 1u;   // DOWN_2 = full left
  if (turn == 4u) return 2u;   // UP_2   = full right
  return 0u;
}

static inline uint8_t softStalkLaneChangeFullDetentTurnPure(uint8_t dir) {
  if (dir == 1u) return 8u;
  if (dir == 2u) return 4u;
  return 0u;
}

// The 0x3F5 fallback may only drive the detector while no real 0x249 stalk
// frame has been seen recently. Otherwise the same physical tap is counted
// twice and a manual heavy press is mistaken for a light tap.
static inline bool softStalkLaneChangeFallbackAllowedPure(uint32_t now,
                                                          uint32_t lastStalkMs) {
  if (lastStalkMs == 0u) return true;
  return (uint32_t)(now - lastStalkMs) > SOFT_STALK_LC_STALK_LIVE_MS_PURE;
}

static inline void softStalkBurstArmPure(SoftStalkLaneChangeBurstPure &b,
                                         uint8_t dir, uint32_t now) {
  b.dir = (dir == 1u || dir == 2u) ? dir : 0u;
  b.untilMs = b.dir ? (now + SOFT_STALK_LC_BURST_MS_PURE) : 0u;
}

static inline void softStalkBurstClearPure(SoftStalkLaneChangeBurstPure &b) {
  b.dir = 0u;
  b.untilMs = 0u;
}

// One overlay frame per live stock frame while the burst window is open.
// The burst stops early when the driver reaches the full detent themselves,
// when AP leaves auto steer, or when the bus no longer carries stock 0x249.
static inline bool softStalkBurstShouldSendPure(SoftStalkLaneChangeBurstPure &b,
                                                uint32_t now, uint8_t stockTurn,
                                                bool dasAllows, bool busFresh) {
  if (b.dir == 0u) return false;
  if (!dasAllows || (int32_t)(b.untilMs - now) <= 0) {
    softStalkBurstClearPure(b);
    return false;
  }
  if (!busFresh) return false;
  if (softStalkLaneChangeFullDetentDirPure(stockTurn) == b.dir) {
    softStalkBurstClearPure(b);
    return false;
  }
  return true;
}
