#pragma once

#include "CoreMinimal.h"
#include "U06SkillTypes.h"
#include "U06SkillDataAsset.h"

// Pure C++ Authority Tooltip formatter (U06.06-07).
// Generates every numeric and rule field directly from FSkillDefinition (+ TagEnhancement + PvPOverride).
// Zero hardcoded skill numbers in UI; zero UObject/World dependency.
namespace AnimeMMORPG::U06
{
struct ANIMEMMORPG_API FSkillTooltipData
{
    uint32 SkillCode = 0;
    FName StableName = NAME_None;
    FString DisplayName;
    FString ShortSummary;
    FString ProfessionLabel;
    FString SpecLabel;
    FString ReplacesLabel;
    ERuleSet ActiveRuleSet = ERuleSet::PvE;

    int32 HitCount = 0;
    int32 TotalRawDamagePvE = 0;
    int32 TotalRawDamagePvP = 0;
    TArray<int32> WindowRawDamagesPvE;
    TArray<int32> WindowRawDamagesPvP;

    double StartupSeconds = 0.;
    double ActiveSpanSeconds = 0.;
    double RecoverySeconds = 0.;
    double TotalDurationSeconds = 0.;

    double EnergyCost = 0.;
    int32 AmmoCost = 0;
    double CooldownPvE = 0.;
    double CooldownPvP = 0.;
    int32 MaxCharges = 1;

    EDeliveryKind DeliveryKind = EDeliveryKind::SelfUtility;
    FString DeliverySummary;
    double RangeMeters = 0.;

    bool bCanFeint = false;
    bool bInterrupt = false;
    bool bUnblockable = false;
    bool bParryable = false;
    bool bBenefitsFromAimSteady = false;
    bool bHasTagEnhancement = false;

    TArray<FString> SpecialRules;
    FString TagEnhancementSummary;

    bool bHasPvPAdjustment = false;
    FString PvPHeader;
    TArray<FString> PvPAdjustments;
};

class ANIMEMMORPG_API FSkillTooltipFormatter
{
public:
    static const FSkillRegistry& SharedCatalog();
    static FString ProfessionDisplayName(EProfession Profession);
    static FString SpecDisplayName(EProfession Profession, ESpecTag Spec);
    static FString SpecTradeoffSummary(EProfession Profession, ESpecTag Spec, const FSkillRegistry& Registry);
    static FSkillTooltipData Build(const FSkillDefinition& BaseDef, ERuleSet ActiveRuleSet, const FSkillRegistry* Registry = nullptr);
    static FString FormatPlainText(const FSkillTooltipData& Data);
};
}
