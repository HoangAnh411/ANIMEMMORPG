#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"
#include "U07PersistenceTypes.h"
#include "U09/U09Types.h"
#include "U07BackendSubsystem.generated.h"

class APlayerController;
class AU01Character;
class AU03EncounterGameMode;
class UU07AuthFlowWidget;

struct FU07ServerPlayerSession
{
    FU07JoinTicketPayload Ticket;
    FU07LeaseInfo Lease;
    FU07CharacterSnapshot Snapshot;
    TWeakObjectPtr<AU03EncounterGameMode> GameMode;
    bool bPendingHydration = true;
    bool bHydrated = false;
    bool bReleaseSent = false;
    int32 HighestCommittedBuildRevision = 1;
    int32 PendingBuildRevision = 1;
    FTimerHandle HeartbeatTimer;
};

DECLARE_MULTICAST_DELEGATE(FU07SessionStateChangedDelegate);

UCLASS()
class ANIMEMMORPG_API UU07BackendSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // Explicit opt-in configuration (U07-Q4: 0 network traffic when BackendBaseUrl is empty).
    bool IsBackendConfigured() const { return !BackendBaseUrl.IsEmpty(); }
    const FString& GetBackendBaseUrl() const { return BackendBaseUrl; }
    void SetBackendBaseUrl(const FString& InUrl);
    const FString& GetTargetServerId() const { return TargetServerId; }
    void SetTargetServerId(const FString& InServerId) { TargetServerId = InServerId; }
    const FString& GetServerInstanceId() const { return ServerInstanceId; }
    bool ShouldAutoShowAuthFlowOnBoot() const { return bAutoShowAuthOnBoot && IsBackendConfigured() && !IsRunningDedicatedServer(); }

    // Server-side authority guard (secrets loaded strictly from server env vars; NEVER on client).
    bool HasServerCredentials() const { return !ServerKey.IsEmpty() && !TicketHmacSecret.IsEmpty(); }
    bool IsServerPersistenceEnabled() const { return IsBackendConfigured() && HasServerCredentials(); }

    // Client-side RAM-only session state.
    bool HasActiveAccountSession() const { return ActiveSession.IsValid(); }
    const FU07AccountSession& GetActiveAccountSession() const { return ActiveSession; }
    const TArray<FU07CharacterSnapshot>& GetCachedCharacters() const { return CachedCharacters; }
    const FString& GetLastClientNotice() const { return LastClientNotice; }
    FU07SessionStateChangedDelegate OnSessionStateChanged;

    // ---------------- Public Client API (/api/v1/*) ----------------
    void CheckHealth(TFunction<void(bool /*bOk*/, int32 /*SchemaVersion*/, int32 /*ManifestVersion*/, const FU07ApiError&)> Callback);
    void RegisterWithInvite(
        const FString& InviteCode,
        const FString& Username,
        const FString& Password,
        TFunction<void(bool /*bOk*/, const FU07AccountSession&, const FU07ApiError&)> Callback);
    void Login(
        const FString& Username,
        const FString& Password,
        TFunction<void(bool /*bOk*/, const FU07AccountSession&, const FU07ApiError&)> Callback);
    void Logout(TFunction<void(bool /*bOk*/, const FU07ApiError&)> Callback);
    void FetchCharacters(TFunction<void(bool /*bOk*/, const TArray<FU07CharacterSnapshot>&, const FU07ApiError&)> Callback);
    void CreateCharacter(
        const FString& Name,
        AnimeMMORPG::U06::EProfession Profession,
        const FU07AppearanceSpec& Appearance,
        TFunction<void(bool /*bOk*/, const FU07CharacterSnapshot&, const FU07ApiError&)> Callback);
    void DeleteCharacter(
        const FString& CharacterId,
        TFunction<void(bool /*bOk*/, const FU07ApiError&)> Callback);
    void RequestJoinTicket(
        const FString& CharacterId,
        const FString& InTargetServerId,
        TFunction<void(bool /*bOk*/, const FU07JoinTicketResponse&, const FU07ApiError&)> Callback,
        const FString& RequestedInstanceId = FString());
    bool TravelToServerWithTicket(APlayerController* PC, const FString& ServerAddress, const FString& Ticket);

    // ---------------- U09 Party / Dungeon / PvP Coordination API (/api/v1/*) ----------------
    void PartyCreate(const FString& CharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback);
    void PartyInvite(const FString& CharacterId, const FString& TargetCharacterName, TFunction<void(bool, const FU09PartyInviteInfo&, const FU07ApiError&)> Callback);
    void PartyRespond(const FString& CharacterId, const FString& InviteId, bool bAccept, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback);
    void PartyLeave(const FString& CharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback);
    void PartyKick(const FString& CharacterId, const FString& TargetCharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback);
    void PartyDisband(const FString& CharacterId, TFunction<void(bool, const FU07ApiError&)> Callback);
    void FetchPartyMe(const FString& CharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU09InstanceAssignment&, const FU07ApiError&)> Callback);
    void StartDungeonInstance(const FString& CharacterId, EU09DungeonMode Mode, TFunction<void(bool, const FU09InstanceAssignment&, const FU07ApiError&)> Callback);
    void PvPQueueJoin(const FString& CharacterId, TFunction<void(bool, const FU09PvPQueueStatus&, const FU07ApiError&)> Callback);
    void PvPQueueLeave(const FString& CharacterId, TFunction<void(bool, const FU07ApiError&)> Callback);
    void FetchPvPQueueStatus(const FString& CharacterId, TFunction<void(bool, const FU09PvPQueueStatus&, const FU07ApiError&)> Callback);
    void FetchActiveAssignment(const FString& CharacterId, TFunction<void(bool, const FU09InstanceAssignment&, const FU07ApiError&)> Callback);

    // ---------------- U09 Internal Server Coordination API (/internal/v1/*) ----------------
    void RegisterServerInstance(
        const FString& Address,
        const FString& Role,
        int32 Capacity,
        const TArray<FString>& ActiveInstanceIds,
        TFunction<void(bool, const FU07ApiError&)> Callback);
    void FetchInstanceRoster(
        const FString& InstanceId,
        TFunction<void(bool, const FU09InstanceAssignment&, const TArray<FString>& /*MemberIds*/, const FU07ApiError&)> Callback);
    void ReportInstanceState(
        const FString& InstanceId,
        const FString& State,
        const TSharedPtr<FJsonObject>& SummaryObj,
        TOptional<bool> bBossCombat,
        TFunction<void(bool, const FU07ApiError&)> Callback);
    void ReportInstanceMemberEvent(
        const FString& InstanceId,
        const FString& CharacterId,
        const FString& EventName,
        double GraceSeconds,
        TFunction<void(bool, const FU07ApiError&)> Callback);

    // ---------------- Internal Game Server API (/internal/v1/*) ----------------
    bool VerifyJoinTicketOffline(const FString& Ticket, FU07JoinTicketPayload& OutPayload, FU07ApiError& OutError) const;
    void HandleServerPreLogin(const FString& Options, FString& InOutErrorMessage) const;
    bool RegisterServerPendingLogin(APlayerController* PC, const FString& Options);
    bool IsControllerPendingHydration(const AController* Controller) const;
    bool HasHydratedSession(const AController* Controller) const;
    const FU07ServerPlayerSession* FindServerSession(const AController* Controller) const;
    FU07ServerPlayerSession* FindMutableServerSession(AController* Controller);
    void ApplyReceiptToServerSession(APlayerController* PC, const FU07TransactionReceipt& Receipt, bool bKeepHealthRatio = true);
    void BeginServerClaimForPlayer(AU03EncounterGameMode* GameMode, APlayerController* NewPlayer);
    void HandleServerLogout(AController* Exiting);
    void HandleServerPawnBuildSwitch(
        APlayerController* PC,
        AnimeMMORPG::U06::EProfession NewProf,
        AnimeMMORPG::U06::ESpecTag NewSpec,
        const TArray<uint32>& SlotCodes);

    void CommitServerTransaction(
        const FU07TransactionRequest& Request,
        TFunction<void(bool /*bOk*/, const FU07TransactionReceipt&, const FU07ApiError&)> Callback);
    void CommitServerRewardGrant(
        APlayerController* PC,
        const FString& IdempotencyKey,
        int64 GoldAmount,
        const FString& ItemDefId,
        int32 ItemQty,
        int64 XpAmount,
        const FString& Reason,
        TFunction<void(bool /*bOk*/, const FU07TransactionReceipt&, const FU07ApiError&)> Callback,
        const FString& FaultInjectMode = FString());

    // Helper for UI & test driver logging (always secret-redacted).
    void EmitStructuredEvent(const TCHAR* Tag, const TSharedRef<FJsonObject>& Payload) const;
    TArray<FString> CollectRedactionSecrets() const;

    // Non-Shipping deterministic E2E test file command processor (-U07NetTestCommands=).
    void PollNetTestCommands(UWorld* World);

private:
    FString BackendBaseUrl;
    FString TargetServerId = TEXT("srv_local_01");
    FString ServerInstanceId = TEXT("srv_local_01");
    bool bAutoShowAuthOnBoot = false;
    bool bServerAuthAllowed = false;

    // Server-only secrets (empty on all client processes).
    FString ServerKey;
    FString TicketHmacSecret;

    // Client-only RAM session state.
    FU07AccountSession ActiveSession;
    TArray<FU07CharacterSnapshot> CachedCharacters;
    FString LastClientNotice;

    // Server-side active/pending player leases.
    TMap<TWeakObjectPtr<AController>, FU07ServerPlayerSession> ServerSessions;

    // Non-Shipping E2E command file state.
    FString NetTestCommandFile;
    FString LastNetTestCommand;

    void SendHttpJsonRequest(
        const FString& Verb,
        const FString& Path,
        const TSharedPtr<FJsonObject>& BodyObj,
        bool bUseBearerAuth,
        bool bUseServerAuth,
        TFunction<void(bool /*bOk*/, int32 /*HttpStatus*/, const TSharedPtr<FJsonObject>& /*Data*/, const FU07ApiError&)> Callback);

    void ConfigureLocalhostProxyBypassIfNeeded() const;
    void SendServerHeartbeat(TWeakObjectPtr<AController> WeakController);
    void SendServerRelease(const FU07ServerPlayerSession& Session, const FString& Reason);
    void KickForFencedLease(TWeakObjectPtr<AController> WeakController, const FU07ApiError& Err);
};

// Lightweight world bridge: attaches U07 opt-in UI on L_Boot and polls optional non-Shipping E2E test commands.
UCLASS()
class ANIMEMMORPG_API UU07WorldBridgeSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickable() const override;

    void OpenAuthOverlayOnLocalPlayer();
    void CloseAuthOverlay();
    bool IsAuthOverlayOpen() const;

private:
    UPROPERTY(Transient) TObjectPtr<UU07AuthFlowWidget> AuthWidget;
    bool bHasTestCommandDriver = false;
    bool bTriedAutoOpenOnBoot = false;
    float PollAccumulator = 0.f;
};
