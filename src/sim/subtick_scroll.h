#pragma once

#include <stdint.h>

namespace mc::sim {

// Defers on-foot weapon-cycle inputs (mouse wheel / Q / E) captured on renderless subticks when
// renderSubmitHz >= 60 so origIdle runs ProcessWeaponSwitch together with 0x53C077 / 0x53E981 mod hooks.
void SubtickScrollReset();
void SubtickScrollBeginSubtick(bool allowDefer, bool &outChangedDisable);
void SubtickScrollEndSubtick(bool changedDisable);
void SubtickScrollBeforeUpdatePads();
void SubtickScrollAfterUpdatePads(bool inSimOnlyTick, uint32_t renderSubmitHz);
bool SubtickScrollHasPending();
void SubtickScrollObserveSlot(bool inSimOnlyTick);
void SubtickGpEventReset();
void SubtickGpEventInvoke(void(__cdecl *origFn)(), bool inSimOnlyTick);

} // namespace mc::sim
