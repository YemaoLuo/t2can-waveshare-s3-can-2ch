#include <cassert>
#include <cstdint>
#include <cstring>
#include "tlssc_replay_pure.h"

static TlsscReplayStatePure armedState(uint32_t now, uint8_t bus) {
  const uint8_t payload[8] = {0x1B, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77};
  TlsscReplayStatePure s = {};
  tlsscReplayStateResetPure(s);
  assert(tlsscReplayArmPure(s, bus, payload, 8, now));
  return s;
}

static void testBusMapping() {
  assert(tlsscReplayBusForTopologyPure(true) == TLSSC_REPLAY_BUS_CAN_A_PURE);
  assert(tlsscReplayBusForTopologyPure(false) == TLSSC_REPLAY_BUS_CAN_B_PURE);
}

static void testGate() {
  // Both switches are required on every topology. Banned Car is deliberately
  // not part of the gate: it is forced off on Model YL / S 2017.
  assert(tlsscReplayGatePure(true, true));
  assert(!tlsscReplayGatePure(false, true));
  assert(!tlsscReplayGatePure(true, false));
  assert(!tlsscReplayGatePure(false, false));
}

static void testCacheRoundTrip() {
  uint8_t packed[TLSSC_REPLAY_CACHE_BYTES_PURE] = {};
  const uint8_t payload[8] = {0x1B, 0x00, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
  assert(tlsscReplayCachePackPure(packed, TLSSC_REPLAY_BUS_CAN_B_PURE, payload, 8));
  assert(packed[0] == TLSSC_REPLAY_CACHE_VERSION_PURE);
  assert(packed[1] == 8u);
  assert(packed[2] == TLSSC_REPLAY_BUS_CAN_B_PURE);
  assert(packed[3] == 1u);

  uint8_t bus = 0, dlc = 0, data[8] = {};
  assert(tlsscReplayCacheUnpackPure(packed, bus, data, dlc));
  assert(bus == TLSSC_REPLAY_BUS_CAN_B_PURE);
  assert(dlc == 8u);
  assert(memcmp(data, payload, 8) == 0);

  // Short DLC keeps the unused tail zeroed.
  uint8_t shortPacked[TLSSC_REPLAY_CACHE_BYTES_PURE] = {};
  assert(tlsscReplayCachePackPure(shortPacked, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 3));
  uint8_t shortBus = 0, shortDlc = 0, shortData[8] = {};
  assert(tlsscReplayCacheUnpackPure(shortPacked, shortBus, shortData, shortDlc));
  assert(shortBus == TLSSC_REPLAY_BUS_CAN_A_PURE);
  assert(shortDlc == 3u);
  assert(shortData[0] == 0x1B && shortData[2] == 0xAA);
  assert(shortData[3] == 0u && shortData[7] == 0u);
}

static void testCacheRejectsInvalid() {
  const uint8_t payload[8] = {0x1B, 1, 2, 3, 4, 5, 6, 7};
  uint8_t packed[TLSSC_REPLAY_CACHE_BYTES_PURE] = {};

  assert(!tlsscReplayCachePackPure(packed, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 0));
  assert(!tlsscReplayCachePackPure(packed, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 9));
  assert(!tlsscReplayCachePackPure(packed, TLSSC_REPLAY_BUS_NONE_PURE, payload, 8));
  assert(!tlsscReplayCachePackPure(packed, 9u, payload, 8));
  assert(!tlsscReplayCachePackPure(nullptr, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 8));
  assert(!tlsscReplayCachePackPure(packed, TLSSC_REPLAY_BUS_CAN_A_PURE, nullptr, 8));

  uint8_t bus = 0, dlc = 0, data[8] = {};
  assert(tlsscReplayCachePackPure(packed, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 8));

  uint8_t bad[TLSSC_REPLAY_CACHE_BYTES_PURE] = {};
  memcpy(bad, packed, sizeof(bad));

  bad[0] = TLSSC_REPLAY_CACHE_VERSION_PURE + 1u;
  assert(!tlsscReplayCacheUnpackPure(bad, bus, data, dlc));

  memcpy(bad, packed, sizeof(bad));
  bad[3] = 0u;
  assert(!tlsscReplayCacheUnpackPure(bad, bus, data, dlc));

  memcpy(bad, packed, sizeof(bad));
  bad[1] = 0u;
  assert(!tlsscReplayCacheUnpackPure(bad, bus, data, dlc));

  memcpy(bad, packed, sizeof(bad));
  bad[1] = 9u;
  assert(!tlsscReplayCacheUnpackPure(bad, bus, data, dlc));

  memcpy(bad, packed, sizeof(bad));
  bad[2] = 0u;
  assert(!tlsscReplayCacheUnpackPure(bad, bus, data, dlc));

  memcpy(bad, packed, sizeof(bad));
  bad[2] = 7u;
  assert(!tlsscReplayCacheUnpackPure(bad, bus, data, dlc));

  assert(!tlsscReplayCacheUnpackPure(nullptr, bus, data, dlc));
  assert(!tlsscReplayCacheUnpackPure(packed, bus, nullptr, dlc));
}

static void testArmAndWindowStart() {
  const uint8_t payload[8] = {0x1B, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70};
  TlsscReplayStatePure s = {};
  tlsscReplayStateResetPure(s);
  assert(s.state == TLSSC_REPLAY_IDLE_PURE);

  assert(!tlsscReplayArmPure(s, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 0, 1000u));
  assert(!tlsscReplayArmPure(s, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 9, 1000u));
  assert(!tlsscReplayArmPure(s, TLSSC_REPLAY_BUS_NONE_PURE, payload, 8, 1000u));
  assert(!tlsscReplayArmPure(s, TLSSC_REPLAY_BUS_CAN_A_PURE, nullptr, 8, 1000u));
  assert(s.state == TLSSC_REPLAY_IDLE_PURE);

  assert(tlsscReplayArmPure(s, TLSSC_REPLAY_BUS_CAN_A_PURE, payload, 8, 1000u));
  assert(s.state == TLSSC_REPLAY_ARMED_PURE);
  assert(s.bus == TLSSC_REPLAY_BUS_CAN_A_PURE);
  assert(s.dlc == 8u);
  assert(s.frames == 0u);
  assert(memcmp(s.data, payload, 8) == 0);

  // ARMED never transmits: the window has not opened yet.
  assert(!tlsscReplayTickPure(s, 1000u));
  assert(!tlsscReplayTickPure(s, 5000u));

  tlsscReplayBusFramePure(s, 2400u);
  assert(s.state == TLSSC_REPLAY_ACTIVE_PURE);
  assert(s.windowStartMs == 2400u);
  assert(tlsscReplayWindowOpenPure(s));

  // The first ACTIVE tick transmits immediately.
  assert(tlsscReplayTickPure(s, 2400u));
}

static void testBusFrameOnlyOpensOnce() {
  TlsscReplayStatePure s = armedState(1000u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 2000u);
  const uint32_t firstStart = s.windowStartMs;
  tlsscReplayBusFramePure(s, 9000u);
  assert(s.windowStartMs == firstStart);

  TlsscReplayStatePure idle = {};
  tlsscReplayStateResetPure(idle);
  tlsscReplayBusFramePure(idle, 3000u);
  assert(idle.state == TLSSC_REPLAY_IDLE_PURE);
}

static void testIntervalThrottle() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 0u);

  assert(tlsscReplayTickPure(s, 0u));
  tlsscReplayMarkAttemptPure(s, 0u);
  assert(s.frames == 1u);

  // 10 Hz: nothing inside the interval, one attempt at the boundary.
  assert(!tlsscReplayTickPure(s, 99u));
  assert(tlsscReplayTickPure(s, 100u));
  tlsscReplayMarkAttemptPure(s, 100u);
  assert(s.frames == 2u);

  assert(!tlsscReplayTickPure(s, 199u));
  assert(tlsscReplayTickPure(s, 200u));
}

static void testWindowExpiry() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 1000u);

  assert(tlsscReplayTickPure(s, 1000u));
  tlsscReplayMarkAttemptPure(s, 1000u);

  // Last valid instant is just before 61 s.
  assert(tlsscReplayTickPure(s, 1000u + TLSSC_REPLAY_WINDOW_MS_PURE - 1u));
  tlsscReplayMarkAttemptPure(s, 1000u + TLSSC_REPLAY_WINDOW_MS_PURE - 1u);

  // At exactly 60 s the window closes instead of transmitting.
  assert(!tlsscReplayTickPure(s, 1000u + TLSSC_REPLAY_WINDOW_MS_PURE));
  assert(s.state == TLSSC_REPLAY_DONE_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_WINDOW_PURE);
}

static void testFrameBudget() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 0u);

  for (uint16_t i = 0; i < TLSSC_REPLAY_MAX_FRAMES_PURE; ++i) {
    const uint32_t now = (uint32_t)i * TLSSC_REPLAY_INTERVAL_MS_PURE;
    assert(tlsscReplayTickPure(s, now));
    tlsscReplayMarkAttemptPure(s, now);
  }
  assert(s.frames == TLSSC_REPLAY_MAX_FRAMES_PURE);

  // Budget exhausted before the 60 s window would have expired.
  assert(!tlsscReplayTickPure(s, TLSSC_REPLAY_MAX_FRAMES_PURE * TLSSC_REPLAY_INTERVAL_MS_PURE));
  assert(s.state == TLSSC_REPLAY_DONE_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE);
}

static void testStopIsTerminal() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_A_PURE);
  tlsscReplayBusFramePure(s, 500u);

  tlsscReplayStopPure(s, TLSSC_REPLAY_STOP_DISABLED_PURE);
  assert(s.state == TLSSC_REPLAY_DONE_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_DISABLED_PURE);

  // A second stop reason never overwrites the first.
  tlsscReplayStopPure(s, TLSSC_REPLAY_STOP_WINDOW_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_DISABLED_PURE);

  // DONE never transmits and a stock frame cannot revive it.
  assert(!tlsscReplayTickPure(s, 100000u));
  tlsscReplayYieldPure(s, 100000u);
  assert(s.state == TLSSC_REPLAY_DONE_PURE);
  assert(!tlsscReplayTickPure(s, 200000u));

  // IDLE stop is a no-op so a gate that closes before arming stays IDLE.
  TlsscReplayStatePure idle = {};
  tlsscReplayStateResetPure(idle);
  tlsscReplayStopPure(idle, TLSSC_REPLAY_STOP_DISABLED_PURE);
  assert(idle.state == TLSSC_REPLAY_IDLE_PURE);
  assert(idle.stopReason == TLSSC_REPLAY_STOP_NONE_PURE);
}

static void testYieldFromArmed() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_A_PURE);
  assert(s.state == TLSSC_REPLAY_ARMED_PURE);

  // A stock 0x331 before the window opened anchors the window and yields.
  tlsscReplayYieldPure(s, 1200u);
  assert(s.state == TLSSC_REPLAY_YIELD_PURE);
  assert(s.windowStartMs == 1200u);
  assert(s.lastStockMs == 1200u);
  assert(s.yields == 1u);

  // Still yielding inside 2 s.
  assert(!tlsscReplayTickPure(s, 3199u));

  // 2 s of stock silence resumes replay from the surviving window.
  assert(tlsscReplayTickPure(s, 3200u));
  assert(s.state == TLSSC_REPLAY_ACTIVE_PURE);
}

static void testYieldStaysPausedWhileStockKeepsArriving() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 0u);

  assert(tlsscReplayTickPure(s, 0u));
  tlsscReplayMarkAttemptPure(s, 0u);

  // Stock frames every 1.5 s keep replay paused indefinitely.
  tlsscReplayYieldPure(s, 1500u);
  assert(!tlsscReplayTickPure(s, 3000u));
  tlsscReplayYieldPure(s, 3000u);
  assert(!tlsscReplayTickPure(s, 4500u));
  tlsscReplayYieldPure(s, 4500u);
  assert(s.state == TLSSC_REPLAY_YIELD_PURE);
  assert(s.yields == 3u);

  // Silence for 2 s resumes.
  assert(tlsscReplayTickPure(s, 6500u));
  assert(s.state == TLSSC_REPLAY_ACTIVE_PURE);
}

static void testYieldResumesWithinWindow() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 0u);

  tlsscReplayYieldPure(s, 5000u);
  assert(!tlsscReplayTickPure(s, 6999u));
  assert(tlsscReplayTickPure(s, 7000u));
  assert(s.frames == 0u);
  tlsscReplayMarkAttemptPure(s, 7000u);
  assert(s.frames == 1u);

  // The original 60 s anchor is preserved across yields.
  assert(s.windowStartMs == 0u);
  tlsscReplayYieldPure(s, 59000u);
  assert(!tlsscReplayTickPure(s, 60999u));
  assert(!tlsscReplayTickPure(s, 61000u));
  assert(s.state == TLSSC_REPLAY_DONE_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_WINDOW_PURE);
}

static void testYieldHonoursFrameBudget() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 0u);
  s.frames = TLSSC_REPLAY_MAX_FRAMES_PURE;
  tlsscReplayYieldPure(s, 1000u);

  // Budget is already exhausted: the yield cannot resume.
  assert(!tlsscReplayTickPure(s, 3000u));
  assert(s.state == TLSSC_REPLAY_DONE_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE);
}

static void testYieldOnIdleIsNoOp() {
  TlsscReplayStatePure s = {};
  tlsscReplayStateResetPure(s);
  tlsscReplayYieldPure(s, 100u);
  assert(s.state == TLSSC_REPLAY_IDLE_PURE);
  assert(s.yields == 0u);
}

static void testWraparound() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  const uint32_t start = 0xFFFFFF00u;
  tlsscReplayBusFramePure(s, start);

  assert(tlsscReplayTickPure(s, start));
  tlsscReplayMarkAttemptPure(s, start);

  // 100 ms later, across the 32-bit wrap.
  const uint32_t later = start + TLSSC_REPLAY_INTERVAL_MS_PURE;
  assert(tlsscReplayTickPure(s, later));

  // Window expiry also survives the wrap.
  tlsscReplayMarkAttemptPure(s, later);
  assert(!tlsscReplayTickPure(s, start + TLSSC_REPLAY_WINDOW_MS_PURE));
  assert(s.state == TLSSC_REPLAY_DONE_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_WINDOW_PURE);
}

static void testResetClears() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_A_PURE);
  tlsscReplayBusFramePure(s, 10u);
  tlsscReplayMarkAttemptPure(s, 10u);
  tlsscReplayStopPure(s, TLSSC_REPLAY_STOP_TOPOLOGY_PURE);

  tlsscReplayStateResetPure(s);
  assert(s.state == TLSSC_REPLAY_IDLE_PURE);
  assert(s.stopReason == TLSSC_REPLAY_STOP_NONE_PURE);
  assert(s.frames == 0u);
  assert(s.bus == TLSSC_REPLAY_BUS_NONE_PURE);
  assert(s.dlc == 0u);
  assert(s.windowStartMs == 0u);
}

static void testFrameCounterSaturates() {
  TlsscReplayStatePure s = {};
  tlsscReplayStateResetPure(s);
  s.frames = 0xFFFFu;
  tlsscReplayMarkAttemptPure(s, 123u);
  assert(s.frames == 0xFFFFu);
}

static void testNames() {
  assert(strcmp(tlsscReplayStateNamePure(TLSSC_REPLAY_IDLE_PURE), "IDLE") == 0);
  assert(strcmp(tlsscReplayStateNamePure(TLSSC_REPLAY_ARMED_PURE), "ARMED") == 0);
  assert(strcmp(tlsscReplayStateNamePure(TLSSC_REPLAY_ACTIVE_PURE), "ACTIVE") == 0);
  assert(strcmp(tlsscReplayStateNamePure(TLSSC_REPLAY_YIELD_PURE), "YIELD") == 0);
  assert(strcmp(tlsscReplayStateNamePure(TLSSC_REPLAY_DONE_PURE), "DONE") == 0);
  assert(strcmp(tlsscReplayStateNamePure(200u), "UNKNOWN") == 0);

  assert(strcmp(tlsscReplayStopNamePure(TLSSC_REPLAY_STOP_NONE_PURE), "NONE") == 0);
  assert(strcmp(tlsscReplayStopNamePure(TLSSC_REPLAY_STOP_DISABLED_PURE), "DISABLED") == 0);
  assert(strcmp(tlsscReplayStopNamePure(TLSSC_REPLAY_STOP_NO_CACHE_PURE), "NO_CACHE") == 0);
  assert(strcmp(tlsscReplayStopNamePure(TLSSC_REPLAY_STOP_BUS_MISMATCH_PURE), "BUS_MISMATCH") == 0);
  assert(strcmp(tlsscReplayStopNamePure(TLSSC_REPLAY_STOP_WINDOW_PURE), "WINDOW") == 0);
  assert(strcmp(tlsscReplayStopNamePure(TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE), "FRAME_BUDGET") == 0);
  assert(strcmp(tlsscReplayStopNamePure(TLSSC_REPLAY_STOP_TOPOLOGY_PURE), "TOPOLOGY") == 0);
  assert(strcmp(tlsscReplayStopNamePure(200u), "UNKNOWN") == 0);
}

static void testBlockedKeepsBudgetAndCadence() {
  TlsscReplayStatePure s = armedState(0u, TLSSC_REPLAY_BUS_CAN_B_PURE);
  tlsscReplayBusFramePure(s, 0u);

  // A closed transport gate must not spend the frame budget...
  assert(tlsscReplayTickPure(s, 0u));
  tlsscReplayMarkBlockedPure(s, 0u);
  assert(s.frames == 0u);
  // ...but it still holds the 10 Hz cadence instead of retrying at loop rate.
  assert(!tlsscReplayTickPure(s, TLSSC_REPLAY_INTERVAL_MS_PURE - 1u));
  assert(tlsscReplayTickPure(s, TLSSC_REPLAY_INTERVAL_MS_PURE));
  tlsscReplayMarkBlockedPure(s, TLSSC_REPLAY_INTERVAL_MS_PURE);
  assert(s.frames == 0u);

  // The budget is intact once the gate opens.
  assert(tlsscReplayTickPure(s, 2u * TLSSC_REPLAY_INTERVAL_MS_PURE));
  tlsscReplayMarkAttemptPure(s, 2u * TLSSC_REPLAY_INTERVAL_MS_PURE);
  assert(s.frames == 1u);

  // An exhausted budget still terminates the replay.
  s.frames = TLSSC_REPLAY_MAX_FRAMES_PURE;
  assert(!tlsscReplayTickPure(s, 3u * TLSSC_REPLAY_INTERVAL_MS_PURE));
  assert(s.stopReason == TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE);
}

int main() {
  testBusMapping();
  testNames();
  testGate();
  testCacheRoundTrip();
  testCacheRejectsInvalid();
  testArmAndWindowStart();
  testBusFrameOnlyOpensOnce();
  testIntervalThrottle();
  testWindowExpiry();
  testFrameBudget();
  testStopIsTerminal();
  testYieldFromArmed();
  testYieldStaysPausedWhileStockKeepsArriving();
  testYieldResumesWithinWindow();
  testYieldHonoursFrameBudget();
  testYieldOnIdleIsNoOp();
  testWraparound();
  testResetClears();
  testFrameCounterSaturates();
  testBlockedKeepsBudgetAndCadence();
  return 0;
}
