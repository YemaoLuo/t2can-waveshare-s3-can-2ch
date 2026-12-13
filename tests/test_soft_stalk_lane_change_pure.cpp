// Host tests for AP soft-stalk lane-change gating.
#include <cassert>
#include <cstdio>
#include "../soft_stalk_lane_change_pure.h"

static bool observe(SoftStalkLaneChangeStatePure &s, uint8_t turn, uint32_t now,
                    bool feature, bool alc, bool supported,
                    bool dasValid, uint8_t dasState) {
  bool newTap = false;
  return softStalkLaneChangeObservePure(s, turn, now, feature, alc,
                                        supported, dasValid, dasState, newTap);
}

int main() {
  assert(softStalkLaneChangeLightTurnDirPure(6u) == 1u);
  assert(softStalkLaneChangeLightTurnDirPure(1u) == 1u);
  assert(softStalkLaneChangeLightTurnDirPure(2u) == 2u);
  assert(softStalkLaneChangeLightTurnDirPure(8u) == 0u);
  assert(softStalkLaneChangeLightTurnDirPure(4u) == 0u);
  assert(softStalkLaneChangeLightTurnDirPure(0u) == 0u);

  SoftStalkLaneChangeStatePure s = {};
  softStalkLaneChangeResetPure(s);

  // Only strict auto steer (DAS state 3) arms the upgrade.
  const uint8_t lightLeft = 6u;
  assert(!observe(s, lightLeft, 1000u, true, true, true, true, 5u));  // NOA
  s = {};
  assert(observe(s, lightLeft, 1000u, true, true, true, true, 4u));  // AUTOSTEER-RESTRICTED
  s = {};
  assert(!observe(s, lightLeft, 1000u, true, true, true, true, 6u));  // FSD/EAP
  s = {};
  assert(!observe(s, lightLeft, 1000u, true, true, true, false, 3u)); // stale DAS
  s = {};
  assert(!observe(s, lightLeft, 1000u, false, true, true, true, 3u)); // switch off
  s = {};
  assert(!observe(s, lightLeft, 1000u, true, false, true, true, 3u)); // ALC off
  s = {};
  assert(!observe(s, lightLeft, 1000u, true, true, false, true, 3u)); // stalkless
  s = {};
  assert(observe(s, lightLeft, 1000u, true, true, true, true, 3u));

  // One upgrade per tap: held frames and mirrored CAN frames do not re-arm.
  assert(!observe(s, lightLeft, 1010u, true, true, true, true, 3u));
  assert(!observe(s, lightLeft, 1200u, true, true, true, true, 3u));
  // A different direction is a new tap, but the debounce still applies.
  assert(!observe(s, 2u, 1300u, true, true, true, true, 3u));
  s = {};
  assert(observe(s, lightLeft, 2000u, true, true, true, true, 3u));
  assert(!observe(s, lightLeft, 2100u, true, true, true, true, 3u));
  assert(!observe(s, 2u, 2700u, true, true, true, true, 3u));
  // Re-arm only after the stalk returns to idle and the debounce expires.
  assert(!observe(s, 0u, 2800u, true, true, true, true, 3u));
  assert(observe(s, 2u, 2900u, true, true, true, true, 3u));

  // Full-detent frames never upgrade anything.
  s = {};
  assert(!observe(s, 8u, 3000u, true, true, true, true, 3u));
  assert(!observe(s, 4u, 3100u, true, true, true, true, 3u));

  uint8_t dir = 0u;
  uint8_t f[8] = {0};
  assert(!softStalkLaneChangeIndicatorDirPure(f, 8, dir));
  f[0] = 0x01; assert(softStalkLaneChangeIndicatorDirPure(f, 8, dir) && dir == 1u);
  f[0] = 0x04; assert(softStalkLaneChangeIndicatorDirPure(f, 8, dir) && dir == 2u);
  f[0] = 0x11; assert(!softStalkLaneChangeIndicatorDirPure(f, 8, dir));  // hazard
  f[0] = 0x01; assert(!softStalkLaneChangeIndicatorDirPure(f, 4, dir));

  std::printf("soft stalk lane change gating: PASS\n");
  return 0;
}
