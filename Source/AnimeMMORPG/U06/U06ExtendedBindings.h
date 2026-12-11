#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "U01/U01Settings.h"

// Settings v3 extension for U06 (slots R, F, 1, 2, 3, 4 + Reload C + SkillScreen K).
// Layered cleanly alongside U01::FPreferences so all U01/U03 settings regression tests stay 100% intact.
namespace AnimeMMORPG::U06
{
enum EExtendedControl : int32
{
    SkillR = 0,
    SkillF = 1,
    Skill1 = 2,
    Skill2 = 3,
    Skill3 = 4,
    Skill4 = 5,
    Reload = 6,
    SkillScreen = 7,
    ExtendedControlCount = 8
};

struct ANIMEMMORPG_API FExtendedPreferences
{
    FExtendedPreferences();
    TArray<FKey> Keys;
};

ANIMEMMORPG_API bool AllowedExtendedBinding(FKey Key, FString& Reason);
ANIMEMMORPG_API FString ExtendedBindingError(const U01::FPreferences& Base, const FExtendedPreferences& Ext, int32 ExtendedAction, FKey Key, bool bChord = false);
ANIMEMMORPG_API FString EncodePreferencesV3(const U01::FPreferences& Base, const FExtendedPreferences& Ext);
// Reads v1, v2, and v3 JSON cleanly without modifying input; reports recovery notices if fields/conflicts are repaired.
ANIMEMMORPG_API FString DecodePreferencesV3(const FString& JsonText, U01::FPreferences& OutBase, FExtendedPreferences& OutExt);
}
