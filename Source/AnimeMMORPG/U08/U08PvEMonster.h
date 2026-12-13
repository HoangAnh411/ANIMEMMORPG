#pragma once

#include "CoreMinimal.h"
#include "U03/U03Encounter.h"
#include "U06/U06SkillTypes.h"
#include "U08PvETypes.h"
#include "U08PvEMonster.generated.h"

class UTextRenderComponent;
class UU03TelegraphComponent;

namespace AnimeMMORPG::U08
{
namespace MonsterSkillCode
{
    constexpr uint32 MeleeSlash       = 7001u;
    constexpr uint32 RangedShot       = 7002u;
    constexpr uint32 MobileDashStrike = 7003u;
    constexpr uint32 MobileQuickSlash = 7004u;
    constexpr uint32 EliteConeCleave  = 7005u;
    constexpr uint32 EliteShockwave   = 7006u;
    constexpr uint32 EliteCharge      = 7007u;
}

class ANIMEMMORPG_API FU08MonsterSkillCatalog
{
public:
    static TArray<U06::FSkillDefinition> BuildSkillsForArchetype(const FString& ArchetypeId);
    static uint8 ImmuneHardCCMaskForArchetype(const FString& ArchetypeId);
    static FString TelegraphLabelForSkill(uint32 SkillCode);
};
} // namespace AnimeMMORPG::U08

// U08 server-authoritative PvE Monster subclassing AU03Monster without affecting U03/U05 Encounters.
UCLASS()
class ANIMEMMORPG_API AU08PvEMonster : public AU03Monster
{
    GENERATED_BODY()
public:
    AU08PvEMonster(const FObjectInitializer& Initializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Configurable on map placement or dynamic spawn.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="U08|PvE")
    FString ArchetypeId = TEXT("U08_MELEE");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="U08|PvE")
    FString MobSpawnId;

    UPROPERTY(Replicated)
    uint8 PvEAIState = 0; // AnimeMMORPG::U03::EMonsterState

    UPROPERTY(Replicated)
    uint32 DeathGeneration = 0;

    // Authority configuration helper for programmatic spawns/tests.
    void InitializeArchetypeAuthority(const FString& InArchetypeId, const FString& InMobSpawnId);

    const AnimeMMORPG::U08::FU08MonsterArchetypeDef* GetArchetypeDef() const;
    AnimeMMORPG::U03::EMonsterState GetPvEState() const { return static_cast<AnimeMMORPG::U03::EMonsterState>(PvEAIState); }
    FVector GetHomeLocation() const { return HomeLocation; }
    double GetHomeYaw() const { return HomeYaw; }
    bool IsReturning() const { return GetPvEState() == AnimeMMORPG::U03::EMonsterState::Return; }
    bool IsDefeatedState() const { return GetPvEState() == AnimeMMORPG::U03::EMonsterState::Defeated; }
    AActor* GetCurrentTarget() const { return CurrentTarget.Get(); }

    // Called exclusively by UU08PvEWorldSubsystem on server.
    void RecordDamageContributor(AActor* SourceActor, int32 Damage, double Now);
    const TMap<TWeakObjectPtr<AActor>, int32>& GetDamageContributors() const { return DamageContributors; }
    void ClearDamageContributors() { DamageContributors.Empty(); }
    void EnterReturnState(double Now);
    void ResetCleanAtHome(double Now);
    void HandleDefeatedAt(double Now);
    void ForceRespawnNow(double Now);

    void StepBeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet);
    void StepAfterBarrier(double At);

private:
    FVector HomeLocation = FVector::ZeroVector;
    double HomeYaw = 0.;
    bool bArchetypeConfigured = false;
    bool bResetOnBarrier = false;
    TWeakObjectPtr<AActor> CurrentTarget;
    double LostLosSince = -1.;
    double ReturnStartedAt = -1.;
    double RespawnAtSeconds = -1.;
    uint64 MonsterCommandSeq = 0;
    TMap<TWeakObjectPtr<AActor>, int32> DamageContributors;

    UPROPERTY(Transient) TObjectPtr<UTextRenderComponent> NameplateComponent;

    void ApplyArchetypeServerConfig();
    void UpdateVisualsAndTelegraph();
    AU01Character* FindBestAggroTarget(double At, const TFunction<FVector(AActor*, double)>& Feet) const;
    bool IsValidHostileTarget(const AU01Character* Candidate) const;
    int32 ChooseReadySkillSlot(double DistCm, double Now) const;
};
