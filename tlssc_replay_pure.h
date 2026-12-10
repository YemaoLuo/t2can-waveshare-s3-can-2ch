#pragma once
#include <stdint.h>
#include <string.h>

// TLSSC NO-REBOOT REPLAY (pure logic)
//
// A stock 0x331 only reappears once the head unit has finished booting, so the
// read-modify-resend restore path cannot cover the first seconds of a vehicle
// power cycle. The replay path re-sends the last patched payload at 10 Hz for
// at most 60 s after the target bus first shows traffic, and hands control
// back to the read-modify-resend path as soon as a stock 0x331 is observed.
//
// The window anchor is the first frame seen on the target bus, not boot time:
// a silent bus means the head unit is still down and replaying would be blind.
//
// Bus mapping:
//   CAN B / TWAI      -> standard Model 3 / Y chassis (0x331 on Chassis CAN)
//   CAN A / MCP2515   -> Model YL and Model S 2017 party (0x331 on Party CAN)
//
// No Arduino, NVS or CAN dependency: this header is exercised from host tests.

static constexpr uint32_t TLSSC_REPLAY_WINDOW_MS_PURE = 60000u;
static constexpr uint32_t TLSSC_REPLAY_INTERVAL_MS_PURE = 100u;
static constexpr uint32_t TLSSC_REPLAY_STOCK_YIELD_MS_PURE = 2000u;
static constexpr uint16_t TLSSC_REPLAY_MAX_FRAMES_PURE = 600u;
static constexpr uint8_t TLSSC_REPLAY_CACHE_VERSION_PURE = 1u;
static constexpr uint8_t TLSSC_REPLAY_CACHE_BYTES_PURE = 12u;

enum TlsscReplayBusPure : uint8_t {
  TLSSC_REPLAY_BUS_NONE_PURE = 0,
  TLSSC_REPLAY_BUS_CAN_B_PURE = 1,  // Standard 3/Y chassis (TWAI)
  TLSSC_REPLAY_BUS_CAN_A_PURE = 2   // Model YL / S 2017 party (MCP2515)
};

enum TlsscReplayStateCodePure : uint8_t {
  TLSSC_REPLAY_IDLE_PURE = 0,    // no cache, gate closed, or waiting to arm
  TLSSC_REPLAY_ARMED_PURE = 1,   // armed, waiting for the first bus frame
  TLSSC_REPLAY_ACTIVE_PURE = 2,  // replay window open
  TLSSC_REPLAY_DONE_PURE = 3,    // window closed for this boot
  TLSSC_REPLAY_YIELD_PURE = 4    // stock 0x331 present, waiting for 2 s silence
};

enum TlsscReplayStopPure : uint8_t {
  TLSSC_REPLAY_STOP_NONE_PURE = 0,
  TLSSC_REPLAY_STOP_DISABLED_PURE = 1,
  TLSSC_REPLAY_STOP_NO_CACHE_PURE = 2,
  TLSSC_REPLAY_STOP_BUS_MISMATCH_PURE = 3,
  TLSSC_REPLAY_STOP_WINDOW_PURE = 4,
  TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE = 5,
  TLSSC_REPLAY_STOP_TOPOLOGY_PURE = 6
};

struct TlsscReplayStatePure {
  uint8_t state;
  uint8_t bus;
  uint8_t dlc;
  uint8_t stopReason;
  uint16_t frames;
  uint16_t yields;
  uint32_t windowStartMs;
  uint32_t lastTxMs;
  uint32_t lastStockMs;
  uint8_t data[8];
};

static inline const char *tlsscReplayStateNamePure(uint8_t state) {
  switch (state) {
    case TLSSC_REPLAY_IDLE_PURE: return "IDLE";
    case TLSSC_REPLAY_ARMED_PURE: return "ARMED";
    case TLSSC_REPLAY_ACTIVE_PURE: return "ACTIVE";
    case TLSSC_REPLAY_YIELD_PURE: return "YIELD";
    case TLSSC_REPLAY_DONE_PURE: return "DONE";
    default: return "UNKNOWN";
  }
}

static inline const char *tlsscReplayStopNamePure(uint8_t reason) {
  switch (reason) {
    case TLSSC_REPLAY_STOP_NONE_PURE: return "NONE";
    case TLSSC_REPLAY_STOP_DISABLED_PURE: return "DISABLED";
    case TLSSC_REPLAY_STOP_NO_CACHE_PURE: return "NO_CACHE";
    case TLSSC_REPLAY_STOP_BUS_MISMATCH_PURE: return "BUS_MISMATCH";
    case TLSSC_REPLAY_STOP_WINDOW_PURE: return "WINDOW";
    case TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE: return "FRAME_BUDGET";
    case TLSSC_REPLAY_STOP_TOPOLOGY_PURE: return "TOPOLOGY";
    default: return "UNKNOWN";
  }
}

static inline void tlsscReplayStateResetPure(TlsscReplayStatePure &s) {
  memset(&s, 0, sizeof(s));
  s.state = (uint8_t)TLSSC_REPLAY_IDLE_PURE;
  s.stopReason = (uint8_t)TLSSC_REPLAY_STOP_NONE_PURE;
}

static inline uint8_t tlsscReplayBusForTopologyPure(bool ylTopology) {
  return ylTopology ? (uint8_t)TLSSC_REPLAY_BUS_CAN_A_PURE
                    : (uint8_t)TLSSC_REPLAY_BUS_CAN_B_PURE;
}

// Banned Car is deliberately not part of this gate. It is a separate storage
// slot and is forced off on Model YL / S 2017, so requiring it would silently
// disable replay for every YL / S vehicle while adding nothing on 3 / Y.
static inline bool tlsscReplayGatePure(bool noRebootEnabled, bool restoreEnabled) {
  return noRebootEnabled && restoreEnabled;
}

// Cache record layout: [version][dlc][bus][valid][data 8].
static inline bool tlsscReplayCachePackPure(uint8_t out[TLSSC_REPLAY_CACHE_BYTES_PURE],
                                            uint8_t bus, const uint8_t *data,
                                            uint8_t dlc) {
  if (!out || !data || dlc < 1u || dlc > 8u) return false;
  if (bus != (uint8_t)TLSSC_REPLAY_BUS_CAN_A_PURE &&
      bus != (uint8_t)TLSSC_REPLAY_BUS_CAN_B_PURE)
    return false;
  memset(out, 0, TLSSC_REPLAY_CACHE_BYTES_PURE);
  out[0] = TLSSC_REPLAY_CACHE_VERSION_PURE;
  out[1] = dlc;
  out[2] = bus;
  out[3] = 1u;
  memcpy(out + 4, data, dlc);
  return true;
}

static inline bool tlsscReplayCacheUnpackPure(
    const uint8_t in[TLSSC_REPLAY_CACHE_BYTES_PURE], uint8_t &bus,
    uint8_t *data, uint8_t &dlc) {
  if (!in || !data) return false;
  if (in[0] != TLSSC_REPLAY_CACHE_VERSION_PURE) return false;
  if (in[3] == 0u) return false;
  const uint8_t storedDlc = in[1];
  if (storedDlc < 1u || storedDlc > 8u) return false;
  const uint8_t storedBus = in[2];
  if (storedBus != (uint8_t)TLSSC_REPLAY_BUS_CAN_A_PURE &&
      storedBus != (uint8_t)TLSSC_REPLAY_BUS_CAN_B_PURE)
    return false;
  bus = storedBus;
  dlc = storedDlc;
  memcpy(data, in + 4, storedDlc);
  return true;
}

static inline bool tlsscReplayArmPure(TlsscReplayStatePure &s, uint8_t bus,
                                      const uint8_t *data, uint8_t dlc,
                                      uint32_t now) {
  if (!data || dlc < 1u || dlc > 8u) return false;
  if (bus != (uint8_t)TLSSC_REPLAY_BUS_CAN_A_PURE &&
      bus != (uint8_t)TLSSC_REPLAY_BUS_CAN_B_PURE)
    return false;
  tlsscReplayStateResetPure(s);
  s.bus = bus;
  s.dlc = dlc;
  memcpy(s.data, data, dlc);
  s.state = (uint8_t)TLSSC_REPLAY_ARMED_PURE;
  // Allow the first ACTIVE tick to transmit immediately.
  s.lastTxMs = now - TLSSC_REPLAY_INTERVAL_MS_PURE;
  return true;
}

// First frame on the target bus opens the replay window.
static inline void tlsscReplayBusFramePure(TlsscReplayStatePure &s, uint32_t now) {
  if (s.state != (uint8_t)TLSSC_REPLAY_ARMED_PURE) return;
  s.state = (uint8_t)TLSSC_REPLAY_ACTIVE_PURE;
  s.windowStartMs = now;
  s.lastTxMs = now - TLSSC_REPLAY_INTERVAL_MS_PURE;
}

static inline void tlsscReplayStopPure(TlsscReplayStatePure &s, uint8_t reason) {
  if (s.state == (uint8_t)TLSSC_REPLAY_IDLE_PURE) return;
  if (s.state == (uint8_t)TLSSC_REPLAY_DONE_PURE) return;
  s.state = (uint8_t)TLSSC_REPLAY_DONE_PURE;
  s.stopReason = reason;
}

// A stock 0x331 does not end replay: it yields for 2 s. While the head unit
// keeps sending its own frame the replay stays paused; after 2 s of silence,
// and while the window and frame budget still allow it, replay resumes.
static inline void tlsscReplayYieldPure(TlsscReplayStatePure &s, uint32_t now) {
  if (s.state == (uint8_t)TLSSC_REPLAY_IDLE_PURE) return;
  if (s.state == (uint8_t)TLSSC_REPLAY_DONE_PURE) return;
  if (s.state == (uint8_t)TLSSC_REPLAY_ARMED_PURE) {
    // The head unit is already transmitting before the window opened, so this
    // frame anchors the window instead of a first bus frame.
    tlsscReplayBusFramePure(s, now);
  }
  if (s.state != (uint8_t)TLSSC_REPLAY_ACTIVE_PURE &&
      s.state != (uint8_t)TLSSC_REPLAY_YIELD_PURE)
    return;
  s.state = (uint8_t)TLSSC_REPLAY_YIELD_PURE;
  s.lastStockMs = now;
  if (s.yields < 0xFFFFu) s.yields++;
}

// Returns true when this tick should make a transmit attempt. The caller owns
// the actual send and must always call tlsscReplayMarkAttemptPure() afterwards,
// otherwise a blocked gate would retry at loop rate instead of 10 Hz.
static inline bool tlsscReplayTickPure(TlsscReplayStatePure &s, uint32_t now) {
  if (s.state == (uint8_t)TLSSC_REPLAY_YIELD_PURE) {
    if (s.frames >= TLSSC_REPLAY_MAX_FRAMES_PURE) {
      tlsscReplayStopPure(s, (uint8_t)TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE);
      return false;
    }
    if ((uint32_t)(now - s.windowStartMs) >= TLSSC_REPLAY_WINDOW_MS_PURE) {
      tlsscReplayStopPure(s, (uint8_t)TLSSC_REPLAY_STOP_WINDOW_PURE);
      return false;
    }
    if ((uint32_t)(now - s.lastStockMs) < TLSSC_REPLAY_STOCK_YIELD_MS_PURE)
      return false;
    s.state = (uint8_t)TLSSC_REPLAY_ACTIVE_PURE;
    s.lastTxMs = now - TLSSC_REPLAY_INTERVAL_MS_PURE;
  }
  if (s.state != (uint8_t)TLSSC_REPLAY_ACTIVE_PURE) return false;
  if (s.frames >= TLSSC_REPLAY_MAX_FRAMES_PURE) {
    tlsscReplayStopPure(s, (uint8_t)TLSSC_REPLAY_STOP_FRAME_BUDGET_PURE);
    return false;
  }
  if ((uint32_t)(now - s.windowStartMs) >= TLSSC_REPLAY_WINDOW_MS_PURE) {
    tlsscReplayStopPure(s, (uint8_t)TLSSC_REPLAY_STOP_WINDOW_PURE);
    return false;
  }
  if ((uint32_t)(now - s.lastTxMs) < TLSSC_REPLAY_INTERVAL_MS_PURE) return false;
  return true;
}

// Counts the attempt, not the result: the frame budget bounds bus traffic.
static inline void tlsscReplayMarkAttemptPure(TlsscReplayStatePure &s,
                                              uint32_t now) {
  s.lastTxMs = now;
  if (s.frames < 0xFFFFu) s.frames++;
}

// A gate-blocked tick is not a bus attempt, so it must not spend the frame
// budget: a transport that is closed during early power-up still has the full
// budget once it opens. lastTxMs still advances, otherwise a closed gate would
// retry at loop rate instead of 10 Hz.
static inline void tlsscReplayMarkBlockedPure(TlsscReplayStatePure &s,
                                              uint32_t now) {
  s.lastTxMs = now;
}

static inline bool tlsscReplayWindowOpenPure(const TlsscReplayStatePure &s) {
  return s.state == (uint8_t)TLSSC_REPLAY_ACTIVE_PURE;
}
