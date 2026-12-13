#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "U06/U06SkillTypes.h"
#include "U07/U07PersistenceTypes.h"
#include "U08PvETypes.h"
#include "U08PlayerProgressComponent.generated.h"

class AU01Character;

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU08RepProgressSummary
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U08") bool bHydrated = false;
    UPROPERTY(BlueprintReadOnly, Category="U08") bool bPvEMode = false;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 Level = 1;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 XP = 0;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 XpToNextLevel = 100;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 SkillPointsUnspent = 0;
    UPROPERTY(BlueprintReadOnly, Category="U08") int64 GoldBalance = 0;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 StateVersion = 1;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString RespawnAnchorId;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString RespawnDisplayName;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 EffectiveMaxHP = 1000;
    UPROPERTY(BlueprintReadOnly, Category="U08") double EffectiveAttackFactor = 1.0;
    UPROPERTY(BlueprintReadOnly, Category="U08") double EffectiveDefense = 0.0;
    UPROPERTY(BlueprintReadOnly, Category="U08") double EffectiveCritChance = 0.05;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 IncompatibleEquippedCount = 0;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU08RepRespawnState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U08") bool bAwaitingRespawn = false;
    UPROPERTY(BlueprintReadOnly, Category="U08") double RespawnReadyAtServerSeconds = 0.0;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString AnchorDisplayName;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU08RepSquadMember
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U08") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString Name;
    UPROPERTY(BlueprintReadOnly, Category="U08") uint8 Profession = 0;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 HP = 1000;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 MaxHP = 1000;
    UPROPERTY(BlueprintReadOnly, Category="U08") bool bAlive = true;
    UPROPERTY(BlueprintReadOnly, Category="U08") bool bInShareRange30m = true;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU08RepSquadState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U08") FString SquadId;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString LeaderCharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString PendingInviteFromName;
    UPROPERTY(BlueprintReadOnly, Category="U08") TArray<FU08RepSquadMember> Members;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU08RepErrorBanner
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U08") int32 Sequence = 0;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString ErrorCode;
    UPROPERTY(BlueprintReadOnly, Category="U08") FString Message;
    UPROPERTY(BlueprintReadOnly, Category="U08") uint8 Severity = 0;
    UPROPERTY(BlueprintReadOnly, Category="U08") double ServerTimeSeconds = 0.0;
};

DECLARE_MULTICAST_DELEGATE(FU08ProgressUpdatedDelegate);
DECLARE_MULTICAST_DELEGATE_OneParam(FU08ErrorBannerDelegate, const FU08RepErrorBanner&);

// Strictly owner-only replicated persistence & PvE progression view on AU01Character.
// Dormant (0 stat mutation, 0 network traffic) on U00-U07 non-hydrated pawns.
UCLASS(ClassGroup=(U08))
class ANIMEMMORPG_API UU08PlayerProgressComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UU08PlayerProgressComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Server-only authoritative hydration & stat synchronization.
    void HydrateFromSnapshot(const FU07CharacterSnapshot& Snapshot, bool bInPvEMode, bool bKeepHealthRatio = false);
    void RefreshEffectiveVitalStats(bool bKeepHealthRatio = true);
    void SetRespawnStateAuthority(bool bAwaitingRespawn, double ReadyAtServerSeconds, const FString& AnchorDisplayName);
    void SetSquadStateAuthority(const FU08RepSquadState& NewSquadState);
    void PushErrorBannerAuthority(
        const FString& ErrorCode,
        const FString& RawDetail = FString(),
        AnimeMMORPG::U08::EErrorSeverity Severity = AnimeMMORPG::U08::EErrorSeverity::Error,
        const TArray<FString>& SecretsToRedact = TArray<FString>());

    const FU08RepProgressSummary& GetSummary() const { return Summary; }
    const TArray<FU07SkillRankEntry>& GetSkillRanks() const { return RepSkillRanks; }
    const TArray<FU07ItemInstance>& GetItems() const { return RepItems; }
    const TArray<FU07QuestRecord>& GetQuests() const { return RepQuests; }
    const FU08RepRespawnState& GetRespawnState() const { return RespawnState; }
    const FU08RepSquadState& GetSquadState() const { return SquadState; }
    const FU08RepErrorBanner& GetLastErrorBanner() const { return LastErrorBanner; }

    int32 GetSkillRankForCode(int32 SkillCode) const;
    int32 CountItemsInContainer(const FString& Container) const;
    FU07CharacterSnapshot BuildSnapshotFromCurrent() const;

    // Client-callable PvE interaction & progression requests (strictly validated on Server).
    UFUNCTION(BlueprintCallable, Category="U08") void RequestInteract();
    UFUNCTION(BlueprintCallable, Category="U08") void RequestRespawn();
    UFUNCTION(BlueprintCallable, Category="U08") void RequestUpgradeSkill(int32 SkillCode);
    UFUNCTION(BlueprintCallable, Category="U08") void RequestRespecSkills();
    UFUNCTION(BlueprintCallable, Category="U08") void RequestEquipItem(const FString& ItemInstanceId, int32 TargetSlotIndex);
    UFUNCTION(BlueprintCallable, Category="U08") void RequestMoveItem(const FString& ItemInstanceId, const FString& TargetContainer, int32 TargetSlotIndex = -1);
    UFUNCTION(BlueprintCallable, Category="U08") void RequestClaimOverflowItem(const FString& ItemInstanceId);

    FU08ProgressUpdatedDelegate OnProgressUpdated;
    FU08ErrorBannerDelegate OnErrorBannerReceived;

private:
    UPROPERTY(ReplicatedUsing=OnRep_Progress) FU08RepProgressSummary Summary;
    UPROPERTY(ReplicatedUsing=OnRep_Progress) TArray<FU07SkillRankEntry> RepSkillRanks;
    UPROPERTY(ReplicatedUsing=OnRep_Progress) TArray<FU07ItemInstance> RepItems;
    UPROPERTY(ReplicatedUsing=OnRep_Progress) TArray<FU07QuestRecord> RepQuests;
    UPROPERTY(ReplicatedUsing=OnRep_Progress) FU08RepRespawnState RespawnState;
    UPROPERTY(ReplicatedUsing=OnRep_Progress) FU08RepSquadState SquadState;
    UPROPERTY(ReplicatedUsing=OnRep_ErrorBanner) FU08RepErrorBanner LastErrorBanner;

    FDelegateHandle RuleSetChangedHandle;
    FDelegateHandle BuildSwitchHandle;

    UFUNCTION() void OnRep_Progress();
    UFUNCTION() void OnRep_ErrorBanner();
    UFUNCTION(Client, Reliable) void ClientReceiveErrorBanner(const FU08RepErrorBanner& Banner);
    UFUNCTION(Server, Reliable) void ServerRequestInteract();
    UFUNCTION(Server, Reliable) void ServerRequestRespawn();
    UFUNCTION(Server, Reliable) void ServerRequestUpgradeSkill(int32 SkillCode);
    UFUNCTION(Server, Reliable) void ServerRequestRespecSkills();
    UFUNCTION(Server, Reliable) void ServerRequestEquipItem(const FString& ItemInstanceId, int32 TargetSlotIndex);
    UFUNCTION(Server, Reliable) void ServerRequestMoveItem(const FString& ItemInstanceId, const FString& TargetContainer, int32 TargetSlotIndex);
    UFUNCTION(Server, Reliable) void ServerRequestClaimOverflowItem(const FString& ItemInstanceId);

    AU01Character* OwnerCharacter() const;
    void HandleRuleSetChanged(AnimeMMORPG::U06::ERuleSet NewRuleSet);
    void HandleBuildSwitchCommitted(AnimeMMORPG::U06::EProfession NewProf, AnimeMMORPG::U06::ESpecTag NewSpec, const TArray<uint32>& SlotCodes);
};
