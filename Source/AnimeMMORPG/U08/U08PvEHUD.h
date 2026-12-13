#pragma once

#include "CoreMinimal.h"

class AHUD;
class UCanvas;
class AU01PlayerController;

namespace AnimeMMORPG::U08
{
// Pure C++ HUD overlay for U08 PvE progress bar, [G] interact prompt, and U08.07 error banner.
// Renders zero pixels on non-hydrated U00-U07 maps.
ANIMEMMORPG_API void DrawU08PvEHUD(AHUD* Hud, UCanvas* Canvas, const AU01PlayerController* PC);
}
