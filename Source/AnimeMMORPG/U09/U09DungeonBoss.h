#pragma once

#include "CoreMinimal.h"
#include "U08/U08PvEMonster.h"
#include "U09/U09Types.h"
#include "U02/U02ActionModel.h"
#include "U02/U02VitalModel.h"
#include "U09DungeonBoss.generated.h"

class AU09DungeonCoreActor;

namespace AnimeMMORPG::U09
{
namespace BossSkillCode
{
    constexpr uint32 HeavyCleave       = 8001u;
    constexpr uint32 ArcaneBolt        = 8002u;
    constexpr uint32 DualRingShockwave = 8003u;
    constexpr uint32 CoreOverload      = 8004u;
    constexpr uint32 TargetLockBurst   = 8005u;
    constexpr uint32 ResonanceCore     = 8006u;
}

class ANIMEMMORPG_API FU09BossSkillCatalog
{
public:
    static TArray<U06::FSkillDefinition> BuildBossSkills();
    static uint8 ImmuneHardCCMask();
    static FString TelegraphLabelForSkill(uint32 SkillCode);
};
} // namespace AnimeMMORPG::U09

// Server-authoritative 3-mechanic Dungeon Boss (U09_BOSS_CORE_WARDEN) subclassing AU08PvEMonster.
// All mechanics are solvable by any KiemVu / CoXa team composition (0 missing-class gates).
UCLASS()
class ANIMEMMORPG_API AU09DungeonBoss : public AU08PvEMonster
{
    GENERATED_BODY()
public:
    AU09DungeonBoss(const FObjectInitializer& Initializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    virtual const AnimeMMORPG::U08::FU08MonsterArchetypeDef* GetArchetypeDef() const override;
    virtual void ResetCleanAtHome(double Now) override;
    virtual void HandleDefeatedAt(double Now) override;
    virtual void StepBeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet) override;
    virtual void StepAfterBarrier(double At) override;

    void ConfigureForDungeonModeAuthority(EU09DungeonMode Mode, double SpeedScale = 1.0);
    bool TriggerMechanicForTestAuthority(uint32 SkillCode, double At);
    void DespawnActiveCoresAuthority();

    bool IsStaggerWindowActive() const { return bStaggerWindowActive; }
    bool IsExposedAt(double At) const { return ExposedUntilSeconds > 0.0 && At < ExposedUntilSeconds; }
    bool IsScriptedStunnedAt(double At) const { return ScriptedStunUntilSeconds > 0.0 && At < ScriptedStunUntilSeconds; }

    void OnConfirmedHitAuthority(
        AActor* SourceActor,
        const AnimeMMORPG::U02::FHitCandidate& Hit,
        const AnimeMMORPG::U02::FDamageResult& Result,
        double At);

    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Boss") int32 StaggerCurrent = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Boss") int32 StaggerMax = 1000;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Boss") bool bStaggerWindowActive = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Boss") bool bExposedActive = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Boss") FString ActiveMechanicCue;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Boss") FString LockedTargetName;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Boss") int32 ActiveCoreCount = 0;

    int32 OverloadsBrokenCount = 0;
    int32 CorePhasesBrokenCount = 0;
    int32 DualRingResolvedCount = 0;
    int32 OverloadBurstsCount = 0;

    static constexpr double DualRingInnerDangerCm = 450.0;
    static constexpr double DualRingOuterSafeMaxCm = 800.0;
    static constexpr double DualRingOuterDangerMaxCm = 1800.0;

protected:
    virtual void ApplyArchetypeServerConfig() override;
    virtual void UpdateVisualsAndTelegraph() override;
    virtual AU01Character* FindBestAggroTarget(double At, const TFunction<FVector(AActor*, double)>& Feet) const override;
    virtual bool IsValidHostileTarget(const AU01Character* Candidate) const override;
    virtual int32 ChooseReadySkillSlot(double DistCm, double Now) const override;

private:
    EU09DungeonMode DungeonMode = EU09DungeonMode::Group4;
    double StaggerScale = 1.0;
    int32 ResonanceCoreCount = 2;
    int32 ResonanceCoreMaxHP = 800;

    bool bTriggeredOverload75 = false;
    bool bTriggeredOverload40 = false;
    bool bTriggeredCores55 = false;
    bool bSuppressAISkillsInBarrier = false;
    double EncounterStartedAt = -1.0;
    double ExposedUntilSeconds = -1.0;
    double ScriptedStunUntilSeconds = -1.0;
    double CoreDeadlineSeconds = -1.0;
    uint64 LastResolvedMechanicActionSeq = 0;
    uint64 ActiveStaggerActionSeq = 0;
    bool bPendingDualRingTestResolution = false;

    TWeakObjectPtr<AU01Character> LockedTarget;
    TArray<TWeakObjectPtr<AU09DungeonCoreActor>> ActiveCores;

    void ResolveDualRingShockwave(double At);
    void BeginCoreOverloadWindow(uint64 ActionSeq, double At);
    void FinishCoreOverloadWindow(double At);
    void BreakStaggerWindow(double At, double ExtraStunSeconds = 1.5);
    void SpawnResonanceCores(double At);
    void ResolveCoreTimeoutBurst(double At);
    void ApplyBossDirectAoE(
        double At,
        const FVector& Origin,
        double MinRadiusCm,
        double MaxRadiusCm,
        int32 RawDamage,
        bool bBlockable,
        bool bParryable);
};
