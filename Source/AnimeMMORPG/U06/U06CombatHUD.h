#pragma once

#include "CoreMinimal.h"

class AHUD;
class UCanvas;
class AU01PlayerController;

namespace AnimeMMORPG::U06
{
// Product technical Canvas HUD for U06.06-07:
// Renders profession/spec/ruleset/SafeZone badge, HP+Shield/Energy/Dodge/X,
// Posture (Kiem Vu) vs Ammo+Reload+Reticle (Co Xa), 8 bound skill slots, and Sparring banner.
ANIMEMMORPG_API void DrawU06CombatHUD(AHUD* Hud, UCanvas* Canvas, const AU01PlayerController* PC);
}
