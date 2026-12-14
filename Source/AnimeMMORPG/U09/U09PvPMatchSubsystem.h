#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "U02/U02VitalModel.h"
#include "U07/U07PersistenceTypes.h"
#include "U09/U09Types.h"
#include "U09/U09PvPActors.h"
#include "U09PvPMatchSubsystem.generated.h"

class AController;
class AU01Character;
class AU09DungeonGateActor;
class FJsonObject;

struct FU09PvPFighterSlot
{
    bool bAssigned = false;
    FString CharacterId;
    FString Name;
    FGuid PawnId;
    TWeakObjectPtr<AU01Character> Pawn;
    bool bDisconnected = false;
    double DisconnectedAtSeconds = -1.0;
    double DisconnectGraceDeadlineSeconds = -1.0;

    // Preserved original PvE persistence state (never overwritten by Prep temp build switch per U09-Q4).
    bool bHasOriginalSnapshot = false;
    FU07CharacterSnapshot OriginalSnapshot;
    AnimeMMORPG::U06::EProfession OriginalProf = AnimeMMORPG::U06::EProfession::KiemVu;
    AnimeMMORPG::U06::ESpecTag OriginalSpec = AnimeMMORPG::U06::ESpecTag::Base;
    TArray<uint32> OriginalSlots;

    // Live match stats for UU09PvPResultWidget
    int32 DamageDealt = 0;
    int32 DamageTaken = 0;
    int32 BlocksCount = 0;
    int32 ParriesCount = 0;
    int32 InterruptsCount = 0;
    bool bRestoredToPvE = false;
};

// Server-authoritative 1v1 PvP Match Controller for /Game/AnimeMMORPG/Maps/L_U09_PvPArena (?U09PvP=1).
// Enforces 4-layer PvE<->PvP isolation, Prep temp build switching, SimultaneousKO, Forfeit, and Reconnect Grace.
UCLASS()
class ANIMEMMORPG_API UU09PvPMatchSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;

    bool IsPvPWorldActive() const;
    bool IsMatchActiveNow() const { return IsPvPWorldActive() && MatchState == EU09PvPMatchState::Active; }
    EU09PvPMatchState GetMatchState() const { return MatchState; }
    const FString& GetInstanceId() const { return InstanceId; }

    void ConfigureMatchAuthority(const FString& InInstanceId);
    void SetTimingOverridesForTestAuthority(
        double InWaitingTimeoutSeconds,
        double InPrepDurationSeconds,
        double InMaxMatchDurationSeconds,
        double InDisconnectGraceSeconds,
        double InResultDisplaySeconds);

    // Registration
    void RegisterGate(AU09DungeonGateActor* Gate);
    void UnregisterGate(AU09DungeonGateActor* Gate);
    bool RegisterFighterPawn(AU01Character* Pawn, const FU07CharacterSnapshot* OriginalSnapshotOpt = nullptr, int32 ForcedSlotIndex = -1);
    bool TryReclaimDisconnectedPawn(AController* NewController, const FString& CharacterId);
    void HandlePlayerLogout(AController* Exiting);

    // Combat & world barrier integration (called by UU02CollisionWorld)
    static bool ForSubject(const AActor* Subject);
    static bool CanDamage(const AActor* Source, const AActor* Target);
    static bool ShouldPreservePawnOnDisconnect(const APawn* Pawn);
    void BeforeContacts(double At);
    void AfterBarrier(double At);

    // Confirmed hit / Simultaneous KO / Forfeit / Prep Build / Return Hub
    void RecordConfirmedHitAuthority(AActor* SourceActor, AActor* TargetActor, const AnimeMMORPG::U02::FDamageResult& Result, bool bWasInterrupted);
    void MarkSimultaneousKOAuthority(double At);
    bool TryApplyPrepBuildSwitch(AU01Character* Fighter, AnimeMMORPG::U06::ESpecTag NewSpec, const TArray<uint32>& NewSlots, FString& OutErrorCode);
    bool RequestForfeitAuthority(AU01Character* Fighter, double Now);
    bool RestoreValidPvEStateAuthority(AU01Character* Fighter, double Now);
    bool HandleReturnToHubRequest(AU01Character* Fighter, double Now);

    // Test / Query helpers
    bool AdvancePhaseForTestAuthority(double Now);
    AU09PvPStateActor* GetOrCreateStateActor();
    AU09PvPStateActor* FindStateActor() const;
    AU09DungeonGateActor* FindGate(const FString& GateId) const;
    AU01Character* GetFighterPawn(int32 SlotIndex) const;
    const FU09PvPFighterSlot* GetFighterSlot(int32 SlotIndex) const;
    int32 GetActivePvPPawnCount() const;
    void ForceWaitingTimeoutCheckForTestAuthority(double Now);

private:
    bool bPvPConfigured = false;
    FString InstanceId = TEXT("local-u09-pvp-1");
    EU09PvPMatchState MatchState = EU09PvPMatchState::WaitingForPlayers;
    bool bSimultaneousKOAtBarrier = false;

    double WaitingTimeoutSeconds = AnimeMMORPG::U09::FU09Catalog::PvPWaitingTimeoutSeconds;
    double PrepDurationSeconds = AnimeMMORPG::U09::FU09Catalog::PvPPrepDurationSeconds;
    double MaxMatchDurationSeconds = AnimeMMORPG::U09::FU09Catalog::PvPMaxMatchDurationSeconds;
    double DisconnectGraceSeconds = AnimeMMORPG::U09::FU09Catalog::PvPDisconnectGraceSeconds;
    double ResultDisplaySeconds = AnimeMMORPG::U09::FU09Catalog::PvPResultDisplaySeconds;
    bool bTimingParsedFromUrl = false;

    double WaitingDeadlineSeconds = -1.0;
    double PhaseEndServerSeconds = 0.0;
    double ActiveStartServerSeconds = 0.0;

    FU09PvPFighterSlot Slots[2];
    TArray<TWeakObjectPtr<AU09DungeonGateActor>> Gates;
    TWeakObjectPtr<AU09PvPStateActor> ReplicatedState;
    TMap<TWeakObjectPtr<AActor>, FDelegateHandle> FighterDefeatHandles;
    TSet<FString> CommittedResultKeys;

    void ParseUrlTimingOptionsOnce();
    void DiscoverWorldActors();
    void SetGatesOpen(bool bOpen);
    void ScrubFighterForPvPAuthority(AU01Character* Pawn, bool bInSafeZone, bool bInActiveMatch, double Now);
    void TransitionToPrepCountdown(double Now);
    void TransitionToActive(double Now);
    void FinalizeMatchWithOutcome(
        EU09PvPMatchOutcome OutcomeA,
        EU09PvPMatchOutcome OutcomeB,
        const FString& ReasonLabel,
        double Now);
    void HandleFighterDefeated(AActor* DefeatedActor, AActor* KillerActor, double Now);
    void CommitPvPRewardIdempotent(int32 SlotIdx, EU09PvPMatchOutcome Outcome, const FU09PvPResultSummary& Summary);
    void SyncReplicatedState(double Now);
    FString ResolveCharId(const AU01Character* Pawn) const;
    int32 FindSlotIndexByPawn(const AActor* Pawn) const;
    int32 FindSlotIndexByCharId(const FString& CharId) const;
    void EmitPvPEvent(const TCHAR* EventName, const TSharedRef<FJsonObject>& Payload) const;
};
