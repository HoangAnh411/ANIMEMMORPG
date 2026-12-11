#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "U02/U02ActionModel.h"
#include "U06SkillTypes.h"
#include "U06CombatEntity.generated.h"

class UStaticMeshComponent;

USTRUCT()
struct FU06EntityVisualState
{
    GENERATED_BODY()
    UPROPERTY() uint32 EntityId = 0;
    UPROPERTY() uint8 Kind = 0; // 0=Projectile, 1=Trap, 2=Zone
    UPROPERTY() FGuid SourcePawn;
    UPROPERTY() uint64 SourceLife = 0;
    UPROPERTY() double RadiusCm = 10.;
    UPROPERTY() bool bArmed = false;
};

// Presentation-only replicated proxy for authority Projectile / Trap / Zone entities.
// Never performs overlap or decides damage.
UCLASS(NotBlueprintable)
class ANIMEMMORPG_API AU06CombatEntityActor : public AActor
{
    GENERATED_BODY()
public:
    AU06CombatEntityActor();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void ConfigurePresentation(const FU06EntityVisualState& InState);
    UPROPERTY(ReplicatedUsing=OnRep_Visual) FU06EntityVisualState Visual;
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Marker;
    UFUNCTION() void OnRep_Visual();
    void ApplyVisualScale();
};

namespace AnimeMMORPG::U06
{
enum class ECombatEntityKind : uint8 { Projectile = 0, Trap = 1, Zone = 2 };

struct FCombatEntity
{
    uint32 EntityId = 0;
    ECombatEntityKind Kind = ECombatEntityKind::Projectile;
    U02::FActionId Action;
    FSkillId SkillId;
    uint32 DefinitionVersion = 1;
    uint16 HitIndex = 0;
    int32 RawDamage = 0;
    bool bBlockable = true;
    bool bParryable = false;
    bool bInterrupt = false;
    FDeliverySpec Delivery;
    TArray<FEffectSpec> OnHitTargetEffects;
    TArray<FEffectSpec> OnHitSelfEffects;
    FVector Origin = FVector::ZeroVector;
    FVector Direction = FVector::ForwardVector;
    FVector Velocity = FVector::ZeroVector;
    double StartTime = 0.;
    double ArmedAt = 0.;
    double ExpireAt = 0.;
    double NextTickAt = 0.;
    double WallAt = TNumericLimits<double>::Max();
    int32 RemainingPierce = 1;
    uint16 TicksEmitted = 0;
    bool bTriggered = false;
    bool bAimSteadyBonus = false;
    TArray<FGuid> HitTargets;
    TWeakObjectPtr<AActor> SourceActor;
    TWeakObjectPtr<AU06CombatEntityActor> VisualActor;

    FVector PositionAt(double At) const;
};

struct FHurtboxSample
{
    U02::FLifeId Life;
    uint32 HurtboxId = 0;
    FVector Center0 = FVector::ZeroVector;
    FVector Center1 = FVector::ZeroVector;
    double Radius = 0.;
    AActor* Owner = nullptr;
};

// Pure server-side container owned by UU02CollisionWorld; runs inside DrainAt cooperative barrier.
class ANIMEMMORPG_API FCombatEntityWorld
{
public:
    uint32 SpawnProjectile(
        UWorld* World, AActor* SourceActor, const U02::FActionId& Action, const FSkillId& SkillId,
        uint32 DefinitionVersion, uint16 HitIndex, int32 RawDamage, bool bBlockable, bool bParryable, bool bInterrupt,
        const FDeliverySpec& Delivery, const TArray<FEffectSpec>& TargetEffects, const TArray<FEffectSpec>& SelfEffects,
        FVector Origin, FVector AimDirection, double StartTime, bool bInAimSteady = false);

    uint32 SpawnTrapOrZone(
        UWorld* World, AActor* SourceActor, ECombatEntityKind Kind, const U02::FActionId& Action, const FSkillId& SkillId,
        uint32 DefinitionVersion, uint16 HitIndex, int32 RawDamage, bool bBlockable, bool bParryable, bool bInterrupt,
        const FDeliverySpec& Delivery, const TArray<FEffectSpec>& TargetEffects, const TArray<FEffectSpec>& SelfEffects,
        FVector Location, double StartTime);

    // 3-hook integration with UU02CollisionWorld::DrainAt
    double NextBoundary(
        double SimulationTime, double Through,
        TFunctionRef<TOptional<double>(FVector, FVector)> FirstWallFraction);

    void CollectContacts(
        double SimulationTime, double Through,
        const TArray<FHurtboxSample>& Hurtboxes,
        TFunctionRef<bool(const AActor*, const AActor*)> CanDamage,
        TFunctionRef<bool(U02::FLifeId)> IsSourceAlive,
        TFunctionRef<bool(FVector, FVector, double)> Unobstructed,
        TArray<U02::FHitCandidate>& OutCandidates) const;

    void OnHitConfirmed(uint32 EntityId, const FGuid& TargetPawn, double At);
    bool IsTrapHitAllowed(uint32 EntityId, const FGuid& TargetPawn, double At) const;
    void Advance(double At, TFunctionRef<bool(U02::FLifeId)> IsSourceAlive);
    int32 RevokeBySourceLife(U02::FLifeId Life, double At);
    int32 RevokeBySourcePawn(const FGuid& Pawn, double At);
    void ClearAll();
    const FCombatEntity* Find(uint32 EntityId) const;
    const TArray<FCombatEntity>& GetEntities() const { return Entities; }

private:
    uint32 NextEntityId = 0;
    TArray<FCombatEntity> Entities;
    struct FTrapRehitLock { FGuid SourcePawn; uint8 TrapGroupId = 0; FGuid TargetPawn; double LockUntil = 0.; };
    TArray<FTrapRehitLock> TrapRehitLocks;
    bool IsTrapGroupLocked(const FGuid& SourcePawn, uint8 TrapGroupId, const FGuid& TargetPawn, double At) const;
    void RecordTrapGroupLock(const FGuid& SourcePawn, uint8 TrapGroupId, const FGuid& TargetPawn, double LockUntil);
    void DestroyEntityAt(int32 Index, double At);
    void EnforceTrapCap(const FGuid& SourcePawn, uint8 TrapGroupId, int32 MaxActive, double At);
};
}
