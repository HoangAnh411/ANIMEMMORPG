#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "U02/U02VitalModel.h"
#include "U07/U07PersistenceTypes.h"
#include "U09/U09Types.h"
#include "U09/U09DungeonActors.h"
#include "U09DungeonWorldSubsystem.generated.h"

class AU01Character;
class AU06SafeZoneVolume;
class AU08CheckpointActor;
class AU08PvEMonster;
class AU09DungeonBoss;

UCLASS()
class ANIMEMMORPG_API UU09DungeonWorldSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;

    bool IsDungeonActive() const;
    bool IsBossEncounterActive() const { return bBossEncounterActive; }
    EU09DungeonMode GetDungeonMode() const { return DungeonMode; }
    EU09DungeonStage GetStage() const { return Stage; }
    const FString& GetInstanceId() const { return InstanceId; }
    const FString& GetCurrentAnchorId() const { return CurrentAnchorId; }
    double GetFastE2ESpeedScale() const { return FastE2EScale; }

    void ConfigureDungeonAuthority(const FString& InInstanceId, EU09DungeonMode InMode);
    bool StartDungeonRunAuthority(double At);
    bool EnterBossRoomAuthority(double At);
    void UnlockCheckpointAuthority(const FString& AnchorId, const FString& DisplayName);
    void ForceStageForTestAuthority(EU09DungeonStage NewStage, double At);
    void SetBossEncounterActiveAuthority(bool bActive, double At);

    // Registration (authority)
    void RegisterGate(AU09DungeonGateActor* Gate);
    void UnregisterGate(AU09DungeonGateActor* Gate);
    void RegisterBoss(AU09DungeonBoss* Boss);
    void UnregisterBoss(AU09DungeonBoss* Boss);
    void RegisterResonanceCore(AU09DungeonCoreActor* Core);
    void UnregisterResonanceCore(AU09DungeonCoreActor* Core);
    void RegisterPlayerPawn(AU01Character* Pawn);
    void HandlePlayerLogout(AController* Exiting);

    // Combat & world barrier integration (called by UU02CollisionWorld)
    static bool ForSubject(const AActor* Subject);
    static bool CanDamage(const AActor* Source, const AActor* Target);
    void BeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet);
    void AfterBarrier(double At);

    // Gameplay interactions
    bool HandlePlayerInteract(AU01Character* Pawn);
    bool HandlePlayerRespawnRequest(AU01Character* Pawn);
    bool TryBeginReviveTeammate(AU01Character* Rescuer, AU01Character* DownedTarget, double Now, FString& OutErrorCode);
    void ExecuteWipeResetAuthority(double Now);
    bool TryGrantClearRewardForPawnAuthority(
        AU01Character* Pawn,
        int32 MemberIndex,
        bool& bOutIdempotentReplay,
        FU09DungeonResultSummary& OutSummary);

    // Damage & defeat callbacks
    void HandleMonsterDamage(AActor* SourceActor, AActor* TargetActor, const AnimeMMORPG::U02::FDamageResult& Result, double Now);
    void HandleMonsterDefeated(AActor* DefeatedActor, AActor* KillerActor, double Now);
    void HandlePlayerDamage(AActor* SourceActor, AActor* TargetActor, const AnimeMMORPG::U02::FDamageResult& Result, double Now);
    void HandlePlayerDefeated(AActor* DefeatedActor, AActor* KillerActor, double Now);

    // Query helpers
    AU09DungeonStateActor* GetOrCreateStateActor();
    AU09DungeonStateActor* FindStateActor() const;
    AU09DungeonBoss* GetActiveBoss() const { return ActiveBoss.Get(); }
    AU09DungeonGateActor* FindGate(const FString& GateId) const;
    bool FindCheckpointTransform(const FString& AnchorId, FTransform& OutTransform, FString& OutDisplayName) const;
    bool IsReviveActiveFor(const AU01Character* Rescuer) const;
    int32 GetWipeCount() const { return WipeCount; }
    int32 GetRevivesCount() const { return RevivesCount; }
    const TArray<TWeakObjectPtr<AU08PvEMonster>>& GetActiveRoomMobs() const { return ActiveRoomMobs; }
    const TArray<TWeakObjectPtr<AU09DungeonCoreActor>>& GetResonanceCores() const { return ResonanceCores; }

private:
    struct FActiveReviveState
    {
        bool bActive = false;
        TWeakObjectPtr<AU01Character> Rescuer;
        TWeakObjectPtr<AU01Character> Target;
        double StartAt = 0.0;
        double EndAt = 0.0;
        FVector RescuerStartPos = FVector::ZeroVector;
        uint64 RescuerStartActionSeq = 0;
        uint64 RescuerStartDodgeSeq = 0;
        bool bRescuerStartGuard = false;
    };

    bool bDungeonConfigured = false;
    FString InstanceId = TEXT("local-u09-dungeon-1");
    EU09DungeonMode DungeonMode = EU09DungeonMode::Group4;
    EU09DungeonStage Stage = EU09DungeonStage::Staging;
    bool bBossEncounterActive = false;
    FString CurrentAnchorId = TEXT("U09_DUNGEON_START");
    FString CurrentAnchorDisplayName = TEXT("Sanh Chuan Bi Ham Nguc");
    double FastE2EScale = 1.0;

    int32 WipeCount = 0;
    int32 RevivesCount = 0;
    double RunStartSeconds = 0.0;
    double ClearDurationSeconds = 0.0;
    double WipeResetAtSeconds = -1.0;
    double SoloRespawnAtSeconds = -1.0;
    uint64 LocalItemSerial = 0;

    FActiveReviveState ActiveRevive;

    TArray<TWeakObjectPtr<AU09DungeonGateActor>> Gates;
    TArray<TWeakObjectPtr<AU08PvEMonster>> ActiveRoomMobs;
    TArray<TWeakObjectPtr<AU09DungeonCoreActor>> ResonanceCores;
    TArray<TWeakObjectPtr<AU01Character>> RegisteredPlayers;
    TWeakObjectPtr<AU09DungeonBoss> ActiveBoss;
    TWeakObjectPtr<AU09DungeonStateActor> ReplicatedState;

    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> MobDamageHandles;
    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> MobDefeatHandles;
    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> PlayerDamageHandles;
    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> PlayerDefeatHandles;

    TMap<FString, bool> DisconnectedByCharId;
    TMap<FString, bool> DownedByCharId;
    TMap<FString, FU09DungeonResultSummary> LocalCommittedClearKeys;

    void DiscoverWorldActors();
    void SetGateOpen(const FString& GateId, bool bOpen);
    void SetStagingSafeZonesActive(bool bActive);
    AU08PvEMonster* SpawnRoomMob(const FString& ArchetypeId, const FString& SpawnId, const FVector& Loc, float Yaw);
    AU09DungeonBoss* SpawnOrResetBoss(double Now);
    void ClearActiveRoomMobs();
    void SpawnRoom1Wave1();
    void SpawnRoom1Wave2();
    void SpawnRoom2Elite();
    void AdvanceRoomStateIfCleared(double At);
    void CancelActiveRevive(const FString& ErrorCode, double Now);
    void CompleteActiveRevive(double Now);
    void CheckWipeConditions(double Now);
    void HandleBossDefeated(double Now);
    void GrantDungeonClearRewardsAuthority(double Now);
    void SyncReplicatedState(double Now);
    FString ResolveCharId(const AU01Character* Pawn) const;
    void EnsureLocalSnapshotHydrated(AU01Character* Pawn);
    bool ApplyLocalRewardOps(AU01Character* Pawn, const TArray<FU07TransactionOp>& Ops, bool& bOutOverflow);
    void EmitDungeonEvent(const TCHAR* EventName, const TSharedRef<class FJsonObject>& Payload) const;
};
