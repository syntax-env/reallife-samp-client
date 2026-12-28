#pragma once

#include <stdint.h>

class RakClientInterface;

// Extra SA-MP 0.3.7 world/player RPCs (money, wanted, map icons, RemoveBuilding,
// MoveObject, VehicleParamsEx, chat bubbles, world bounds, explosions, sounds...).
namespace samp {

void RegisterWorldRpcs(RakClientInterface *rak);
void TickWorldRpcs(uint32_t frame);
void ResetWorldRpcs();
uint8_t GetLocalSpecialAction();
void SetLocalSpecialActionState(uint8_t action);
bool IsClockEnabled();

}  // namespace samp
