#include "U08PlayerProgressComponent.h"
#include "U08PvEWorldSubsystem.h"
#include "U09/U09DungeonWorldSubsystem.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

UU08PlayerProgressComponent::UU08PlayerProgressComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

AU01Character* UU08PlayerProgressComponent::OwnerCharacter() const
{
    return Cast<AU01Character>(GetOwner());
}

void UU08PlayerProgressComponent::BeginPlay()
{
    Super::BeginPlay();
    if (AU01Character* Char = OwnerCharacter(); Char && Char->HasAuthority() && Char->Combat)
    {
        RuleSetChangedHandle = Char->Combat->OnRuleSetChanged.AddUObject(this, &UU08PlayerProgressComponent::HandleRuleSetChanged);
        BuildSwitchHandle = Char->Combat->OnBuildSwitchCommitted.AddUObject(this, &UU08PlayerProgressComponent::HandleBuildSwitchCommitted);
    }
}

void UU08PlayerProgressComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (AU01Character* Char = OwnerCharacter(); Char && Char->Combat)
    {
        if (RuleSetChangedHandle.IsValid()) Char->Combat->OnRuleSetChanged.Remove(RuleSetChangedHandle);
        if (BuildSwitchHandle.IsValid()) Char->Combat->OnBuildSwitchCommitted.Remove(BuildSwitchHandle);
    }
    RuleSetChangedHandle.Reset();
    BuildSwitchHandle.Reset();
    OnProgressUpdated.Clear();
    OnErrorBannerReceived.Clear();
    Super::EndPlay(Reason);
}

void UU08PlayerProgressComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // Strict COND_OwnerOnly: private inventory, quests, skill ranks, and error notices never replicate to peers.
    DOREPLIFETIME_CONDITION(UU08PlayerProgressComponent, Summary, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UU08PlayerProgressComponent, RepSkillRanks, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UU08PlayerProgressComponent, RepItems, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UU08PlayerProgressComponent, RepQuests, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UU08PlayerProgressComponent, RespawnState, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UU08PlayerProgressComponent, SquadState, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UU08PlayerProgressComponent, LastErrorBanner, COND_OwnerOnly);
}

void UU08PlayerProgressComponent::HydrateFromSnapshot(const FU07CharacterSnapshot& Snapshot, bool bInPvEMode, bool bKeepHealthRatio)
{
    AU01Character* Char = OwnerCharacter();
    if (!Char || !Char->HasAuthority()) return;

    Summary.bHydrated = !Snapshot.CharacterId.IsEmpty();
    Summary.bPvEMode = bInPvEMode;
    Summary.Level = FMath::Clamp(Snapshot.Level, 1, AnimeMMORPG::U08::FU08PvECatalog::ClosedTestLevelCap);
    Summary.XP = FMath::Max(0, Snapshot.XP);
    Summary.XpToNextLevel = AnimeMMORPG::U08::FU08PvECatalog::XpToNextLevel(Summary.Level);
    Summary.SkillPointsUnspent = FMath::Max(0, Snapshot.SkillPointsUnspent);
    Summary.GoldBalance = Snapshot.GetGold();
    Summary.StateVersion = FMath::Max(1, Snapshot.StateVersion);
    Summary.RespawnAnchorId = Snapshot.RespawnAnchorId;
    if (const auto* Anchor = AnimeMMORPG::U08::FU08PvECatalog::Get().FindAnchor(Snapshot.RespawnAnchorId))
        Summary.RespawnDisplayName = Anchor->DisplayName;
    else
        Summary.RespawnDisplayName = Snapshot.RespawnAnchorId;

    RepSkillRanks = Snapshot.SkillRanks;
    RepItems = Snapshot.Items;
    RepQuests = Snapshot.Quests;

    if (Char->Combat)
        Char->Combat->SetSkillRanksAuthority(Snapshot.GetSkillRanksMap());

    RefreshEffectiveVitalStats(bKeepHealthRatio);
    OnProgressUpdated.Broadcast();
    Char->ForceNetUpdate();
}

void UU08PlayerProgressComponent::RefreshEffectiveVitalStats(bool bKeepHealthRatio)
{
    AU01Character* Char = OwnerCharacter();
    if (!Char || !Char->HasAuthority() || !Summary.bHydrated || !Char->Vital || !Char->Combat) return;

    const auto& Loadout = Char->Combat->GetU06Loadout();
    const auto Prof = static_cast<AnimeMMORPG::U06::EProfession>(Loadout.Profession);
    const auto Rule = static_cast<AnimeMMORPG::U06::ERuleSet>(Loadout.RuleSet);

    const AnimeMMORPG::U08::FU08EffectiveStats Stats =
        AnimeMMORPG::U08::FU08PvECatalog::ComputeEffectiveStats(Summary.Level, Prof, RepItems, Rule);

    Summary.EffectiveMaxHP = Stats.MaxHP;
    Summary.EffectiveAttackFactor = Stats.AttackFactor;
    Summary.EffectiveDefense = Stats.Defense;
    Summary.EffectiveCritChance = Stats.BaseCritChance;
    Summary.IncompatibleEquippedCount = Stats.EquippedIncompatibleCount;

    Char->Vital->ConfigureAuthorityStats(
        Stats.MaxHP,
        Stats.AttackFactor,
        Stats.Defense,
        Stats.BaseCritChance,
        bKeepHealthRatio);

    Char->ForceNetUpdate();
}

void UU08PlayerProgressComponent::SetRespawnStateAuthority(bool bAwaitingRespawn, double ReadyAtServerSeconds, const FString& AnchorDisplayName)
{
    AU01Character* Char = OwnerCharacter();
    if (!Char || !Char->HasAuthority()) return;
    RespawnState.bAwaitingRespawn = bAwaitingRespawn;
    RespawnState.RespawnReadyAtServerSeconds = ReadyAtServerSeconds;
    RespawnState.AnchorDisplayName = AnchorDisplayName;
    OnProgressUpdated.Broadcast();
    Char->ForceNetUpdate();
}

void UU08PlayerProgressComponent::SetSquadStateAuthority(const FU08RepSquadState& NewSquadState)
{
    AU01Character* Char = OwnerCharacter();
    if (!Char || !Char->HasAuthority()) return;
    SquadState = NewSquadState;
    OnProgressUpdated.Broadcast();
    Char->ForceNetUpdate();
}

void UU08PlayerProgressComponent::PushErrorBannerAuthority(
    const FString& ErrorCode,
    const FString& RawDetail,
    AnimeMMORPG::U08::EErrorSeverity Severity,
    const TArray<FString>& SecretsToRedact)
{
    AU01Character* Char = OwnerCharacter();
    if (!Char || !Char->HasAuthority()) return;

    FU08RepErrorBanner Banner;
    Banner.Sequence = LastErrorBanner.Sequence + 1;
    Banner.ErrorCode = ErrorCode;
    Banner.Message = AnimeMMORPG::U08::FormatUserErrorMessage(ErrorCode, RawDetail, SecretsToRedact);
    Banner.Severity = static_cast<uint8>(Severity);
    Banner.ServerTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    LastErrorBanner = Banner;

    ClientReceiveErrorBanner(Banner);
    Char->ForceNetUpdate();
}

int32 UU08PlayerProgressComponent::GetSkillRankForCode(int32 SkillCode) const
{
    for (const auto& Entry : RepSkillRanks)
        if (Entry.SkillCode == SkillCode) return FMath::Clamp(Entry.Rank, 1, AnimeMMORPG::U08::FU08PvECatalog::MaxSkillRank);
    return 1;
}

int32 UU08PlayerProgressComponent::CountItemsInContainer(const FString& Container) const
{
    int32 Count = 0;
    for (const auto& It : RepItems)
        if (It.Container == Container) ++Count;
    return Count;
}

FU07CharacterSnapshot UU08PlayerProgressComponent::BuildSnapshotFromCurrent() const
{
    FU07CharacterSnapshot Snap;
    if (const AU01Character* Char = OwnerCharacter())
    {
        Snap.CharacterId = Char->U07Identity.bHasPersistenceIdentity ? Char->U07Identity.CharacterId
            : (Char->NetworkPawnId.IsValid() ? Char->NetworkPawnId.ToString() : Char->GetName());
        Snap.Name = Char->U07Identity.bHasPersistenceIdentity ? Char->U07Identity.CharacterName : Char->GetName();
        if (Char->Combat)
        {
            const auto& L = Char->Combat->GetU06Loadout();
            Snap.Profession = L.Profession;
            Snap.SpecTag = L.Spec;
            Snap.SlotCodes = L.SlotCodes;
        }
    }
    Snap.Level = Summary.Level;
    Snap.XP = Summary.XP;
    Snap.SkillPointsUnspent = Summary.SkillPointsUnspent;
    Snap.StateVersion = Summary.StateVersion;
    Snap.RespawnMap = TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice");
    Snap.RespawnAnchorId = Summary.RespawnAnchorId.IsEmpty() ? TEXT("U08_HUB_GATE") : Summary.RespawnAnchorId;
    Snap.Wallets.Add({ TEXT("gold"), Summary.GoldBalance });
    Snap.SkillRanks = RepSkillRanks;
    Snap.Items = RepItems;
    Snap.Quests = RepQuests;
    return Snap;
}

void UU08PlayerProgressComponent::RequestInteract()
{
    if (AU01Character* Char = OwnerCharacter())
    {
        if (Char->HasAuthority()) ServerRequestInteract_Implementation();
        else ServerRequestInteract();
    }
}

void UU08PlayerProgressComponent::RequestRespawn()
{
    if (AU01Character* Char = OwnerCharacter())
    {
        if (Char->HasAuthority()) ServerRequestRespawn_Implementation();
        else ServerRequestRespawn();
    }
}

void UU08PlayerProgressComponent::RequestUpgradeSkill(int32 SkillCode)
{
    if (AU01Character* Char = OwnerCharacter())
    {
        if (Char->HasAuthority()) ServerRequestUpgradeSkill_Implementation(SkillCode);
        else ServerRequestUpgradeSkill(SkillCode);
    }
}

void UU08PlayerProgressComponent::RequestRespecSkills()
{
    if (AU01Character* Char = OwnerCharacter())
    {
        if (Char->HasAuthority()) ServerRequestRespecSkills_Implementation();
        else ServerRequestRespecSkills();
    }
}

void UU08PlayerProgressComponent::RequestEquipItem(const FString& ItemInstanceId, int32 TargetSlotIndex)
{
    if (AU01Character* Char = OwnerCharacter())
    {
        if (Char->HasAuthority()) ServerRequestEquipItem_Implementation(ItemInstanceId, TargetSlotIndex);
        else ServerRequestEquipItem(ItemInstanceId, TargetSlotIndex);
    }
}

void UU08PlayerProgressComponent::RequestMoveItem(const FString& ItemInstanceId, const FString& TargetContainer, int32 TargetSlotIndex)
{
    if (AU01Character* Char = OwnerCharacter())
    {
        if (Char->HasAuthority()) ServerRequestMoveItem_Implementation(ItemInstanceId, TargetContainer, TargetSlotIndex);
        else ServerRequestMoveItem(ItemInstanceId, TargetContainer, TargetSlotIndex);
    }
}

void UU08PlayerProgressComponent::RequestClaimOverflowItem(const FString& ItemInstanceId)
{
    if (AU01Character* Char = OwnerCharacter())
    {
        if (Char->HasAuthority()) ServerRequestClaimOverflowItem_Implementation(ItemInstanceId);
        else ServerRequestClaimOverflowItem(ItemInstanceId);
    }
}

void UU08PlayerProgressComponent::ServerRequestInteract_Implementation()
{
    if (AU01Character* Char = OwnerCharacter(); Char && GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>(); Dungeon && Dungeon->IsDungeonActive())
        {
            if (Dungeon->HandlePlayerInteract(Char))
                return;
        }
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->HandlePlayerInteract(Char);
    }
}

void UU08PlayerProgressComponent::ServerRequestRespawn_Implementation()
{
    if (AU01Character* Char = OwnerCharacter(); Char && GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>(); Dungeon && Dungeon->IsDungeonActive())
        {
            Dungeon->HandlePlayerRespawnRequest(Char);
            return;
        }
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->HandlePlayerRespawn(Char);
    }
}

void UU08PlayerProgressComponent::ServerRequestUpgradeSkill_Implementation(int32 SkillCode)
{
    if (AU01Character* Char = OwnerCharacter(); Char && GetWorld())
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->HandleUpgradeSkill(Char, SkillCode);
}

void UU08PlayerProgressComponent::ServerRequestRespecSkills_Implementation()
{
    if (AU01Character* Char = OwnerCharacter(); Char && GetWorld())
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->HandleRespecSkills(Char);
}

void UU08PlayerProgressComponent::ServerRequestEquipItem_Implementation(const FString& ItemInstanceId, int32 TargetSlotIndex)
{
    if (AU01Character* Char = OwnerCharacter(); Char && GetWorld())
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->HandleEquipItem(Char, ItemInstanceId, TargetSlotIndex);
}

void UU08PlayerProgressComponent::ServerRequestMoveItem_Implementation(const FString& ItemInstanceId, const FString& TargetContainer, int32 TargetSlotIndex)
{
    if (AU01Character* Char = OwnerCharacter(); Char && GetWorld())
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->HandleMoveItem(Char, ItemInstanceId, TargetContainer, TargetSlotIndex);
}

void UU08PlayerProgressComponent::ServerRequestClaimOverflowItem_Implementation(const FString& ItemInstanceId)
{
    if (AU01Character* Char = OwnerCharacter(); Char && GetWorld())
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->HandleClaimOverflowItem(Char, ItemInstanceId);
}

void UU08PlayerProgressComponent::HandleRuleSetChanged(AnimeMMORPG::U06::ERuleSet /*NewRuleSet*/)
{
    // Re-evaluate stats immediately so switching to ERuleSet::PvP strips 100% of PvE level/gear bonuses.
    RefreshEffectiveVitalStats(false);
}

void UU08PlayerProgressComponent::HandleBuildSwitchCommitted(AnimeMMORPG::U06::EProfession /*NewProf*/, AnimeMMORPG::U06::ESpecTag /*NewSpec*/, const TArray<uint32>& /*SlotCodes*/)
{
    // Re-evaluate gear compatibility immediately when profession changes (Description.md §3).
    RefreshEffectiveVitalStats(true);
}

void UU08PlayerProgressComponent::OnRep_Progress()
{
    OnProgressUpdated.Broadcast();
}

void UU08PlayerProgressComponent::OnRep_ErrorBanner()
{
    OnErrorBannerReceived.Broadcast(LastErrorBanner);
}

void UU08PlayerProgressComponent::ClientReceiveErrorBanner_Implementation(const FU08RepErrorBanner& Banner)
{
    LastErrorBanner = Banner;
    OnErrorBannerReceived.Broadcast(Banner);
}
