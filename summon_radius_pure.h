#pragma once
#include <stdint.h>
#include <string.h>

// SUMMON RADIUS ZERO (pure logic)
//
// The vehicle publishes its own position on 0x309 and the phone position used
// by the summon radius check on 0x3DB. Rewriting the phone coordinates with the
// vehicle coordinates makes the computed phone-to-vehicle distance 0, so the
// radius check always passes, while 0x3DC (the summon target) is never touched.
//
// Coordinate encoding in both frames: latitude in bits 0..27 and longitude in
// bits 28..56, little-endian signed, 1e-6 degrees per count. Bits 57..63 are
// left exactly as received.
//
// No Arduino, NVS or CAN dependency: this header is exercised from host tests.

static constexpr uint16_t SUMMON_RADIUS_CAR_ID_PURE = 0x309u;
static constexpr uint16_t SUMMON_RADIUS_PHONE_ID_PURE = 0x3DBu;
static constexpr uint8_t SUMMON_RADIUS_DLC_PURE = 8u;
static constexpr uint32_t SUMMON_RADIUS_CAR_FRESH_MS_PURE = 5000u;

struct SummonRadiusFieldPure {
  uint8_t latStart;
  uint8_t latBits;
  uint8_t lonStart;
  uint8_t lonBits;
};

// 0x309: vehicle position. 0x3DB: phone position, same field layout.
static constexpr SummonRadiusFieldPure SUMMON_RADIUS_CAR_FIELD_PURE = {0u, 28u, 28u, 29u};
static constexpr SummonRadiusFieldPure SUMMON_RADIUS_PHONE_FIELD_PURE = {0u, 28u, 28u, 29u};

struct SummonRadiusCarPure {
  bool valid;
  uint32_t lastMs;
  uint8_t data[SUMMON_RADIUS_DLC_PURE];
};

static inline void summonRadiusCarResetPure(SummonRadiusCarPure &s) {
  memset(&s, 0, sizeof(s));
}

static inline bool summonRadiusObserveCarPure(SummonRadiusCarPure &s,
                                              const uint8_t *data, uint8_t dlc,
                                              uint32_t now) {
  if (!data || dlc < SUMMON_RADIUS_DLC_PURE) return false;
  memcpy(s.data, data, SUMMON_RADIUS_DLC_PURE);
  s.valid = true;
  s.lastMs = now;
  return true;
}

// A stale vehicle position would make the injected phone position lag behind
// the car, so the mirror only runs while 0x309 is still arriving.
static inline bool summonRadiusCarFreshPure(const SummonRadiusCarPure &s,
                                            uint32_t now) {
  return s.valid &&
         (uint32_t)(now - s.lastMs) <= SUMMON_RADIUS_CAR_FRESH_MS_PURE;
}

static inline uint64_t summonRadiusMaskPure(const SummonRadiusFieldPure &field) {
  const uint64_t lat =
      ((1ULL << field.latBits) - 1ULL) << field.latStart;
  const uint64_t lon =
      ((1ULL << field.lonBits) - 1ULL) << field.lonStart;
  return lat | lon;
}

static inline uint64_t summonRadiusLoadLe64Pure(const uint8_t *data) {
  uint64_t value = 0;
  for (uint8_t i = 0; i < SUMMON_RADIUS_DLC_PURE; ++i)
    value |= ((uint64_t)data[i]) << (8u * i);
  return value;
}

static inline void summonRadiusStoreLe64Pure(uint8_t *data, uint64_t value) {
  for (uint8_t i = 0; i < SUMMON_RADIUS_DLC_PURE; ++i)
    data[i] = (uint8_t)((value >> (8u * i)) & 0xFFu);
}

// Overwrites only the coordinate fields and resends every other bit as
// received. Returns false when the payload already carries the vehicle
// position, so an echoed injection can never start a transmit loop.
static inline bool summonRadiusPatchPhonePure(const SummonRadiusCarPure &car,
                                              uint8_t *phone, uint8_t dlc) {
  if (!phone || dlc < SUMMON_RADIUS_DLC_PURE || !car.valid) return false;
  const uint64_t phoneMask = summonRadiusMaskPure(SUMMON_RADIUS_PHONE_FIELD_PURE);
  const uint64_t carMask = summonRadiusMaskPure(SUMMON_RADIUS_CAR_FIELD_PURE);
  const uint64_t stock = summonRadiusLoadLe64Pure(phone);
  const uint64_t patched =
      (stock & ~phoneMask) | (summonRadiusLoadLe64Pure(car.data) & carMask);
  if (patched == stock) return false;
  summonRadiusStoreLe64Pure(phone, patched);
  return true;
}
