#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "U02/U02VitalModel.h"
#include "U07/U07PersistenceTypes.h"
#include "U08WorldActors.h"
#include "U08PvEWorldSubsystem.generated.h"

class AU01Character;
class AU08PvEMonster;
class AU08CheckpointActor;
class AU08StorageActor;
class AU08LootDropActor;

UCLASS()
class ANIMEMMORPG_API UU08PvEWorldSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;

    // World actor registration (authority only).
    void RegisterMonster(AU08PvEMonster* Monster);
    void UnregisterMonster(AU08PvEMonster* Monster);
    void RegisterCheckpoint(AU08CheckpointActor* Checkpoint);
    void UnregisterCheckpoint(AU08CheckpointActor* Checkpoint);
    void RegisterStorage(AU08StorageActor* Storage);
    void UnregisterStorage(AU08StorageActor* Storage);
    void RegisterLootDrop(AU08LootDropActor* Drop);
    void UnregisterLootDrop(AU08LootDropActor* Drop);
    void RegisterPlayerPawn(AU01Character* Pawn);

    bool HasPvEContent() const { return !Monsters.IsEmpty() || !Checkpoints.IsEmpty() || !Storages.IsEmpty(); }

    // Combat gating & deterministic barrier integration with UU02CollisionWorld.
    static bool ForSubject(const AActor* Subject);
    static bool CanDamage(const AActor* Source, const AActor* Target);
    void BeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet);
    void AfterBarrier(double At);

    // Server-authoritative PvE gameplay loop actions.
    bool HandlePlayerInteract(AU01Character* Pawn);
    bool HandlePlayerRespawn(AU01Character* Pawn);
    bool HandleUpgradeSkill(AU01Character* Pawn, int32 SkillCode);
    bool HandleRespecSkills(AU01Character* Pawn);
    bool HandleEquipItem(AU01Character* Pawn, const FString& ItemInstanceId, int32 TargetSlotIndex);
    bool HandleMoveItem(AU01Character* Pawn, const FString& ItemInstanceId, const FString& TargetContainer, int32 TargetSlotIndex);
    bool HandleClaimOverflowItem(AU01Character* Pawn, const FString& ItemInstanceId);

    // Query helpers.
    bool FindCheckpointTransform(const FString& AnchorId, FTransform& OutTransform, FString& OutDisplayName) const;
    bool IsPlayerNearStorage(const AU01Character* Pawn, double MaxDistanceCm = 350.) const;
    FString BuildNearestInteractPrompt(const AU01Character* Pawn) const;
    const TArray<TWeakObjectPtr<AU08PvEMonster>>& GetMonsters() const { return Monsters; }
    const TArray<TWeakObjectPtr<AU08LootDropActor>>& GetLootDrops() const { return LootDrops; }
    const TArray<TWeakObjectPtr<AU08CheckpointActor>>& GetCheckpoints() const { return Checkpoints; }
    const TArray<TWeakObjectPtr<AU08StorageActor>>& GetStorages() const { return Storages; }

    // Authority handler bound to player & monster vital death/damage delegates.
    void HandleMonsterDamage(AActor* SourceActor, AActor* TargetActor, const AnimeMMORPG::U02::FDamageResult& Result, double Now);
    void HandleMonsterDefeated(AActor* DefeatedActor, AActor* KillerActor, double Now);
    void HandlePlayerDefeated(AActor* DefeatedActor, AActor* KillerActor, double Now);

    static constexpr double InteractRangeCm = 280.0;
    static constexpr double LootDespawnSeconds = 120.0;
    static constexpr double RespawnDelaySeconds = 0.0;

private:
    TArray<TWeakObjectPtr<AU08PvEMonster>> Monsters;
    TArray<TWeakObjectPtr<AU08CheckpointActor>> Checkpoints;
    TArray<TWeakObjectPtr<AU08StorageActor>> Storages;
    TArray<TWeakObjectPtr<AU08LootDropActor>> LootDrops;
    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> MonsterDamageHandles;
    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> MonsterDefeatHandles;
    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> PlayerDefeatHandles;
    uint64 LocalItemSerial = 0;
    uint64 LocalTxSerial = 0;

    bool TryPickupLootDrop(AU01Character* Pawn, AU08LootDropActor* Drop);
    bool TryActivateCheckpoint(AU01Character* Pawn, AU08CheckpointActor* Checkpoint);
    bool TryOpenStorage(AU01Character* Pawn, AU08StorageActor* Storage);

    void GrantMonsterKillXp(AU01Character* Player, AU08PvEMonster* Monster);
    void GrantEliteVictoryReward(AU01Character* Player, AU08PvEMonster* Monster);
    AU08LootDropActor* SpawnDropForPlayer(AU01Character* Player, AU08PvEMonster* Monster, double Now);

    // Local-authority fallback (standalone / headless Automation when -U07BackendUrl is not active).
    void EnsureLocalSnapshotHydrated(AU01Character* Pawn);
    bool ApplyLocalOpsToPawn(
        AU01Character* Pawn,
        const TArray<FU07TransactionOp>& Ops,
        bool bCheckSafeZoneOOC,
        FString& OutErrorCode);

    void EmitPvEEvent(const TCHAR* EventName, const TSharedRef<class FJsonObject>& Payload) const;
};
