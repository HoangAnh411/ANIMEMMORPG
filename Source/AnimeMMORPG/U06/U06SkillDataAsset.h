#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "U06SkillTypes.h"
#include "U06SkillDataAsset.generated.h"

USTRUCT(BlueprintType)
struct FU06EffectSpecAsset
{
    GENERATED_BODY()
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 Kind = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bTargetSelf = false;
    UPROPERTY(EditDefaultsOnly, Category="U06") double Magnitude = 0.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double DurationSeconds = 0.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double IntervalSeconds = 1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 Ticks = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 HardCC = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 StatMod = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 Tag = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 AmmoAction = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") int64 SourceKey = 0;
    AnimeMMORPG::U06::FEffectSpec ToRuntime() const;
};

USTRUCT(BlueprintType)
struct FU06SkillWindowAsset
{
    GENERATED_BODY()
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 HitIndex = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") double ActiveStartSeconds = 0.16;
    UPROPERTY(EditDefaultsOnly, Category="U06") double ActiveEndSeconds = 0.22;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 RawDamage = 60;
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 DeliveryKind = 0;
    // Design units in meters; converted to cm at ToRuntime() boundary (1 m = 100 cm).
    UPROPERTY(EditDefaultsOnly, Category="U06") FVector BoxFullSizeMeters = FVector(2.0, 1.2, 1.8);
    UPROPERTY(EditDefaultsOnly, Category="U06") FVector BoxCenterFromFeetMeters = FVector(1.0, 0.0, 0.9);
    UPROPERTY(EditDefaultsOnly, Category="U06") double RadiusMeters = 2.0;
    UPROPERTY(EditDefaultsOnly, Category="U06") double HalfAngleDeg = 90.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double HeightMeters = 1.8;
    UPROPERTY(EditDefaultsOnly, Category="U06") double ProjectileSpeedMetersPerSec = 36.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double ProjectileRadiusMeters = 0.10;
    UPROPERTY(EditDefaultsOnly, Category="U06") double MaxRangeMeters = 28.;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 MaxPierce = 1;
    UPROPERTY(EditDefaultsOnly, Category="U06") double DeployMaxRangeMeters = 8.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double ArmDelaySeconds = 0.60;
    UPROPERTY(EditDefaultsOnly, Category="U06") double EntityDurationSeconds = 15.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double TickIntervalSeconds = 1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double EffectRadiusMeters = 1.6;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 MaxActivePerCaster = 2;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bBlockable = true;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bParryable = false;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bInterrupt = false;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<FU06EffectSpecAsset> OnHitTargetEffects;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<FU06EffectSpecAsset> OnHitSelfEffects;
    AnimeMMORPG::U06::FSkillWindow ToRuntime() const;
};

UCLASS(BlueprintType)
class ANIMEMMORPG_API UU06SkillDataAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, Category="U06") FName SkillName = NAME_None;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 SkillCode = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 Version = 1;
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 Profession = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 SpecTag = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") FName ReplacesSkillName = NAME_None;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 ReplacesSkillCode = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") double DurationSeconds = 0.40;
    UPROPERTY(EditDefaultsOnly, Category="U06") double EnergyCost = 0.;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 AmmoCost = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") double CooldownSeconds = 0.;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 MaxCharges = 1;
    UPROPERTY(EditDefaultsOnly, Category="U06") double ChargeRegenSeconds = 0.;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bCanFeint = false;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bInterruptibleStartup = true;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bCanCancelNormalRecovery = true;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bCanCancelByDodgeInStartup = true;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bCanCancelByGuardInStartup = true;
    UPROPERTY(EditDefaultsOnly, Category="U06") double CastMoveSpeedMultiplier = 0.;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<FU06SkillWindowAsset> Windows;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<FU06EffectSpecAsset> OnCastSelfEffects;
    UPROPERTY(EditDefaultsOnly, Category="U06") bool bHasPvPOverride = false;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<int32> PvPWindowRawDamages;
    UPROPERTY(EditDefaultsOnly, Category="U06") double PvPCooldownSeconds = -1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double PvPCCDurationSeconds = -1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double PvPSlowFraction = -1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double PvPSlowDurationSeconds = -1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") double PvPDoTTickDamage = -1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") int32 PvPShieldCapacity = -1;
    UPROPERTY(EditDefaultsOnly, Category="U06") double PvPShieldDurationSeconds = -1.;
    UPROPERTY(EditDefaultsOnly, Category="U06") FString PvPSummaryNote;
    UPROPERTY(EditDefaultsOnly, Category="U06") FString DisplayName;
    UPROPERTY(EditDefaultsOnly, Category="U06") FString ShortSummary;
    UPROPERTY(EditDefaultsOnly, Category="U06") FString MontageKey;

    AnimeMMORPG::U06::FSkillDefinition ToDefinition() const;
};

UCLASS(BlueprintType)
class ANIMEMMORPG_API UU06ClassDataAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, Category="U06") uint8 Profession = 0;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<TObjectPtr<UU06SkillDataAsset>> BaseSkills;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<TObjectPtr<UU06SkillDataAsset>> SpecASkills;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<TObjectPtr<UU06SkillDataAsset>> SpecBSkills;
    UPROPERTY(EditDefaultsOnly, Category="U06") TArray<FName> DefaultSlotNames;
};

namespace AnimeMMORPG::U06
{
// Pure C++ immutable registry for baseline U03 actions and U06 data-driven definitions.
class ANIMEMMORPG_API FSkillRegistry
{
public:
    static constexpr uint32 LegacyBaseCode = 1000u;
    static const FSkillDefinition& FromLegacyAction(uint8 LegacyActionId);
    static FSkillId LegacySkillId(uint8 LegacyActionId);
    void Register(const FSkillDefinition& Def);
    const FSkillDefinition* FindByCode(uint32 Code) const;
    const FSkillDefinition* FindByName(FName Name) const;
    const FSkillDefinition* FindBasicAttack(EProfession Profession) const;
    TArray<FSkillId> AllowedPool(EProfession Profession, ESpecTag Spec) const;
    void ClearCustom();
private:
    TArray<FSkillDefinition> CustomSkills;
};
}
