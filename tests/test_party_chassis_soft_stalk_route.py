from pathlib import Path

root = Path(__file__).resolve().parents[1]
runtime = (root / "can_runtime.h").read_text()
logic = (root / "vehicle_logic.h").read_text()
core = (root / "can_core.h").read_text()
pure = (root / "soft_stalk_lane_change_pure.h").read_text()

mcp = runtime.split("static void canTaskMcp(void* arg) {", 1)[1].split(
    "static void canTaskTwai(void* arg) {", 1
)[0]
stalk_rx = mcp.split(
    "if (!activeProfileIsModelS2017() && partyId == LEFTSTALK_ID", 1
)[1].split("if (activeCanAIsParty()) {", 1)[0]
assert "softStalkLaneChangeObserveFrame(rxf.data, rxf.can_dlc, frameNow)" in stalk_rx
assert "activeCanAIsParty()" in stalk_rx
assert "handle249OnCanA(rxf.data, rxf.can_dlc)" in stalk_rx
assert "activeCanAIsBody()" in stalk_rx

legacy_tick = logic.split("static void blinkATxTick()", 1)[1].split(
    "static void nagApGateSnapshot(", 1
)[0]
assert "activeCanAIsBody() || activeCanAIsParty()" in legacy_tick
assert "sendStalkFrameCanA(turn, txEpoch, directUser)" in legacy_tick

indicator = core.split("static void nagTurnSignalObserveIndicator(", 1)[1].split(
    "static void nagTurnSignalObserveStalk(", 1
)[0]
assert "softStalkLaneChangeIndicatorDecodePure(data, dlc, dir)" in indicator
assert "softStalkLaneChangeObserveIndicator(dir, now)" in indicator
assert "lastIndicatorDir" in pure
assert "softStalkLaneChangeObserveIndicatorPure" in pure

consume = logic.split(
    "static BlinkerTxConsumeResultPure blinkerTxConsumeStockPure(", 1
)[1] if "static BlinkerTxConsumeResultPure blinkerTxConsumeStockPure(" in logic else ""
blinker_pure = (root / "auto_blinker_pure.h").read_text()
consume = blinker_pure.split(
    "static inline BlinkerTxConsumeResultPure blinkerTxConsumeStockPure(", 1
)[1].split("static inline uint8_t blinkerTxDefaultModePure", 1)[0]
assert "if (!physicalStalkIdle)" in consume
assert "sameLightHold" in consume
assert "pendingFromLightTap" in consume
assert "return result;" in consume

print("PASS Party+Chassis soft-stalk CAN A/B route")
