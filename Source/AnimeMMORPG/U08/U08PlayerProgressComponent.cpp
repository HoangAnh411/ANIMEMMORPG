#include "U08PlayerProgressComponent.h"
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
