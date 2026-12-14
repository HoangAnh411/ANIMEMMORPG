#include "U09PvPMatchSubsystem.h"
#include "U09DungeonActors.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U03/U03Encounter.h"
#include "U07/U07BackendSubsystem.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08PvETypes.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogU09PvP, Log, All);

using namespace AnimeMMORPG::U02;
using namespace AnimeMMORPG::U06;
using namespace AnimeMMORPG::U08;
using namespace AnimeMMORPG::U09;

namespace
{
UU07BackendSubsystem* GetActiveU07BackendForPvP(const UWorld* World)
{
    if (!World || !World->GetGameInstance()) return nullptr;
    UU07BackendSubsystem* Sub = World->GetGameInstance()->GetSubsystem<UU07BackendSubsystem>();
    return (Sub && Sub->IsServerPersistenceEnabled()) ? Sub : nullptr;
}

FString BuildPvPReasonLabel(EU09PvPMatchOutcome Outcome)
{
    switch (Outcome)
    {
    case EU09PvPMatchOutcome::Win_KO:
    case EU09PvPMatchOutcome::Loss_KO:
        return TEXT("Ha guc truc tiep (KO)");
    case EU09PvPMatchOutcome::Win_TimeoutHP:
    case EU09PvPMatchOutcome::Loss_TimeoutHP:
        return TEXT("Het gio 300s (hon ty le HP)");
    case EU09PvPMatchOutcome::Draw_Timeout:
        return TEXT("Hoa het gio (bang ty le HP)");
    case EU09PvPMatchOutcome::Draw_SimultaneousKO:
        return TEXT("Hoa chet dong thoi (U09-Q3)");
    case EU09PvPMatchOutcome::Win_Forfeit:
    case EU09PvPMatchOutcome::Loss_Forfeit:
        return TEXT("Dau thu bo tran (Forfeit)");
    case EU09PvPMatchOutcome::Win_DisconnectTimeout:
    case EU09PvPMatchOutcome::Loss_DisconnectTimeout:
        return TEXT("Qua han mat ket noi (Grace 45s)");
    case EU09PvPMatchOutcome::Canceled_NoShow:
        return TEXT("Huy tran (khong du 2 dau thu)");
    default:
        return TEXT("Hoan thanh tran 1v1");
    }
}
} // namespace

bool UU09PvPMatchSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UU09PvPMatchSubsystem::Deinitialize()
{
    for (auto& Pair : FighterDefeatHandles)
    {
        if (AActor* A = Pair.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDefeated.Remove(Pair.Value);
    }
    FighterDefeatHandles.Empty();
    Gates.Empty();
    ReplicatedState.Reset();
    Super::Deinitialize();
}

void UU09PvPMatchSubsystem::ParseUrlTimingOptionsOnce()
{
    if (bTimingParsedFromUrl || !GetWorld()) return;
    bTimingParsedFromUrl = true;
    const FString Opts = GetWorld()->URL.ToString();
    auto ReadPositiveOpt = [&](const TCHAR* Key, double& Target)
    {
        const FString Raw = UGameplayStatics::ParseOption(Opts, Key);
        if (!Raw.IsEmpty())
        {
            const double Val = FCString::Atod(*Raw);
            if (FMath::IsFinite(Val) && Val > 0.1) Target = Val;
        }
    };
    ReadPositiveOpt(TEXT("PvPWaitSeconds"), WaitingTimeoutSeconds);
    ReadPositiveOpt(TEXT("PvPPrepSeconds"), PrepDurationSeconds);
    ReadPositiveOpt(TEXT("PvPMatchSeconds"), MaxMatchDurationSeconds);
    ReadPositiveOpt(TEXT("PvPGraceSeconds"), DisconnectGraceSeconds);
    ReadPositiveOpt(TEXT("PvPResultSeconds"), ResultDisplaySeconds);
}

bool UU09PvPMatchSubsystem::IsPvPWorldActive() const
{
    if (bPvPConfigured) return true;
    const UWorld* W = GetWorld();
    if (!W) return false;
    return W->GetMapName().EndsWith(TEXT("L_U09_PvPArena"))
        || UGameplayStatics::HasOption(W->URL.ToString(), TEXT("U09PvP"));
}

void UU09PvPMatchSubsystem::ConfigureMatchAuthority(const FString& InInstanceId)
{
    ParseUrlTimingOptionsOnce();
    bPvPConfigured = true;
    if (!InInstanceId.IsEmpty()) InstanceId = InInstanceId;
    if (WaitingDeadlineSeconds < 0.0 && MatchState == EU09PvPMatchState::WaitingForPlayers && GetWorld())
    {
        WaitingDeadlineSeconds = GetWorld()->GetTimeSeconds() + WaitingTimeoutSeconds;
        PhaseEndServerSeconds = WaitingDeadlineSeconds;
    }
    DiscoverWorldActors();
    if (MatchState == EU09PvPMatchState::WaitingForPlayers || MatchState == EU09PvPMatchState::PrepCountdown)
    {
        SetGatesOpen(false);
    }
    SyncReplicatedState(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

void UU09PvPMatchSubsystem::SetTimingOverridesForTestAuthority(
    double InWaitingTimeoutSeconds,
    double InPrepDurationSeconds,
    double InMaxMatchDurationSeconds,
    double InDisconnectGraceSeconds,
    double InResultDisplaySeconds)
{
    if (InWaitingTimeoutSeconds > 0.0) WaitingTimeoutSeconds = InWaitingTimeoutSeconds;
    if (InPrepDurationSeconds > 0.0) PrepDurationSeconds = InPrepDurationSeconds;
    if (InMaxMatchDurationSeconds > 0.0) MaxMatchDurationSeconds = InMaxMatchDurationSeconds;
    if (InDisconnectGraceSeconds > 0.0) DisconnectGraceSeconds = InDisconnectGraceSeconds;
    if (InResultDisplaySeconds > 0.0) ResultDisplaySeconds = InResultDisplaySeconds;
    bTimingParsedFromUrl = true;
}

void UU09PvPMatchSubsystem::DiscoverWorldActors()
{
    UWorld* W = GetWorld();
    if (!W) return;
    for (TActorIterator<AU09DungeonGateActor> It(W); It; ++It)
    {
        if (*It && (*It)->GateId.StartsWith(TEXT("PVP_GATE")))
            Gates.AddUnique(*It);
    }
    if (!ReplicatedState.IsValid())
    {
        for (TActorIterator<AU09PvPStateActor> It(W); It; ++It)
        {
            if (*It) { ReplicatedState = *It; break; }
        }
    }
}

void UU09PvPMatchSubsystem::RegisterGate(AU09DungeonGateActor* Gate)
{
    if (Gate && Gate->GateId.StartsWith(TEXT("PVP_GATE")))
    {
        Gates.AddUnique(Gate);
    }
}

void UU09PvPMatchSubsystem::UnregisterGate(AU09DungeonGateActor* Gate)
{
    if (Gate) Gates.RemoveAll([Gate](const auto& W) { return W.Get() == Gate || !W.IsValid(); });
}

void UU09PvPMatchSubsystem::SetGatesOpen(bool bOpen)
{
    DiscoverWorldActors();
    for (const auto& W : Gates)
    {
        if (AU09DungeonGateActor* G = W.Get()) G->SetGateOpenAuthority(bOpen);
    }
}

AU09PvPStateActor* UU09PvPMatchSubsystem::FindStateActor() const
{
    if (ReplicatedState.IsValid()) return ReplicatedState.Get();
    if (const UWorld* W = GetWorld())
    {
        for (TActorIterator<AU09PvPStateActor> It(const_cast<UWorld*>(W)); It; ++It)
        {
            if (*It) return *It;
        }
    }
    return nullptr;
}

AU09PvPStateActor* UU09PvPMatchSubsystem::GetOrCreateStateActor()
{
    if (AU09PvPStateActor* Existing = FindStateActor())
    {
        ReplicatedState = Existing;
        return Existing;
    }
    UWorld* W = GetWorld();
    if (!W || W->GetNetMode() == NM_Client) return nullptr;
    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AU09PvPStateActor* Created = W->SpawnActor<AU09PvPStateActor>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
    ReplicatedState = Created;
    return Created;
}

AU09DungeonGateActor* UU09PvPMatchSubsystem::FindGate(const FString& GateId) const
{
    for (const auto& W : Gates)
    {
        if (AU09DungeonGateActor* G = W.Get(); G && G->GateId == GateId) return G;
    }
    return nullptr;
}

AU01Character* UU09PvPMatchSubsystem::GetFighterPawn(int32 SlotIndex) const
{
    if (SlotIndex < 0 || SlotIndex > 1) return nullptr;
    return Slots[SlotIndex].Pawn.Get();
}

const FU09PvPFighterSlot* UU09PvPMatchSubsystem::GetFighterSlot(int32 SlotIndex) const
{
    if (SlotIndex < 0 || SlotIndex > 1) return nullptr;
    return &Slots[SlotIndex];
}

int32 UU09PvPMatchSubsystem::GetActivePvPPawnCount() const
{
    int32 Count = 0;
    for (int32 I = 0; I < 2; ++I)
    {
        if (Slots[I].Pawn.IsValid() && !Slots[I].Pawn->IsActorBeingDestroyed()) ++Count;
    }
    return Count;
}

FString UU09PvPMatchSubsystem::ResolveCharId(const AU01Character* Pawn) const
{
    if (!Pawn) return FString();
    if (Pawn->U07Identity.bHasPersistenceIdentity && !Pawn->U07Identity.CharacterId.IsEmpty())
        return Pawn->U07Identity.CharacterId;
    return Pawn->NetworkPawnId.IsValid() ? Pawn->NetworkPawnId.ToString() : Pawn->GetName();
}

int32 UU09PvPMatchSubsystem::FindSlotIndexByPawn(const AActor* Pawn) const
{
    if (!Pawn) return INDEX_NONE;
    for (int32 I = 0; I < 2; ++I)
    {
        if (Slots[I].bAssigned && Slots[I].Pawn.Get() == Pawn) return I;
    }
    return INDEX_NONE;
}

int32 UU09PvPMatchSubsystem::FindSlotIndexByCharId(const FString& CharId) const
{
    if (CharId.IsEmpty()) return INDEX_NONE;
    for (int32 I = 0; I < 2; ++I)
    {
        if (Slots[I].bAssigned && Slots[I].CharacterId == CharId) return I;
    }
    return INDEX_NONE;
}

void UU09PvPMatchSubsystem::ScrubFighterForPvPAuthority(AU01Character* Pawn, bool bInSafeZone, bool bInActiveMatch, double Now)
{
    if (!Pawn || !Pawn->HasAuthority()) return;
    UWorld* W = GetWorld();
    if (W)
    {
        if (auto* CW = W->GetSubsystem<UU02CollisionWorld>())
        {
            CW->RevokeAllForBuildSwitch(Pawn->NetworkPawnId, Now);
        }
    }
    if (Pawn->Combat)
    {
        Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvP);
        Pawn->Combat->SetSafeZoneAuthority(bInSafeZone);
        Pawn->Combat->SetInActiveMatchAuthority(bInActiveMatch);
        Pawn->Combat->ScrubAllEffectsAndResetForPvP(Now);
        Pawn->Combat->ClearCombatTimerForStaging();
    }
    if (Pawn->Vital)
    {
        Pawn->Vital->ClearShieldsForBuildSwitch(Now);
        // Standardized 1v1 PvP baseline (0% PvE stats)
        Pawn->Vital->ConfigureAuthorityStats(1000, 1.0, 0.0, 0.05, false);
    }
    if (Pawn->GetU01Movement())
    {
        Pawn->GetU01Movement()->ResetEncounterMotor();
        Pawn->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated, false);
    }
    if (Pawn->Progress)
    {
        Pawn->Progress->RefreshEffectiveVitalStats(false);
    }
    if (W)
    {
        if (auto* CW = W->GetSubsystem<UU02CollisionWorld>())
        {
            CW->RebaseResetSubject(Pawn);
        }
    }
}

bool UU09PvPMatchSubsystem::RegisterFighterPawn(AU01Character* Pawn, const FU07CharacterSnapshot* OriginalSnapshotOpt, int32 ForcedSlotIndex)
{
    if (!Pawn || !Pawn->HasAuthority() || Pawn->IsA<AU03Monster>()) return false;
    ConfigureMatchAuthority(InstanceId);

    const FString CharId = ResolveCharId(Pawn);
    int32 SlotIdx = FindSlotIndexByCharId(CharId);
    if (SlotIdx == INDEX_NONE) SlotIdx = FindSlotIndexByPawn(Pawn);
    if (SlotIdx == INDEX_NONE)
    {
        if (ForcedSlotIndex == 0 || ForcedSlotIndex == 1)
        {
            if (!Slots[ForcedSlotIndex].bAssigned) SlotIdx = ForcedSlotIndex;
        }
        else
        {
            if (!Slots[0].bAssigned) SlotIdx = 0;
            else if (!Slots[1].bAssigned) SlotIdx = 1;
        }
    }
    if (SlotIdx == INDEX_NONE) return false;

    FU09PvPFighterSlot& Slot = Slots[SlotIdx];
    Slot.bAssigned = true;
    Slot.CharacterId = CharId;
    Slot.Name = Pawn->U07Identity.bHasPersistenceIdentity && !Pawn->U07Identity.CharacterName.IsEmpty()
        ? Pawn->U07Identity.CharacterName
        : Pawn->GetName();
    Slot.PawnId = Pawn->NetworkPawnId;
    Slot.Pawn = Pawn;
    Slot.bDisconnected = false;
    Slot.DisconnectedAtSeconds = -1.0;
    Slot.DisconnectGraceDeadlineSeconds = -1.0;
    Slot.bRestoredToPvE = false;

    if (!Slot.bHasOriginalSnapshot)
    {
        if (OriginalSnapshotOpt && !OriginalSnapshotOpt->CharacterId.IsEmpty())
        {
            Slot.OriginalSnapshot = *OriginalSnapshotOpt;
            Slot.bHasOriginalSnapshot = true;
        }
        else if (Pawn->Progress && Pawn->Progress->GetSummary().bHydrated)
        {
            Slot.OriginalSnapshot = Pawn->Progress->BuildSnapshotFromCurrent();
            Slot.bHasOriginalSnapshot = true;
        }
        if (Pawn->Combat)
        {
            const auto& L = Pawn->Combat->GetU06Loadout();
            Slot.OriginalProf = static_cast<EProfession>(L.Profession);
            Slot.OriginalSpec = static_cast<ESpecTag>(L.Spec);
            Slot.OriginalSlots = L.SlotCodes;
        }
        if (Slot.bHasOriginalSnapshot && Slot.OriginalSnapshot.SlotCodes.Num() == 8)
        {
            Slot.OriginalProf = static_cast<EProfession>(Slot.OriginalSnapshot.Profession);
            Slot.OriginalSpec = static_cast<ESpecTag>(Slot.OriginalSnapshot.SpecTag);
            Slot.OriginalSlots = Slot.OriginalSnapshot.SlotCodes;
        }
    }

    if (Pawn->Vital && !FighterDefeatHandles.Contains(Pawn))
    {
        FighterDefeatHandles.Add(Pawn, Pawn->Vital->OnAuthorityDefeated.AddUObject(this, &UU09PvPMatchSubsystem::HandleFighterDefeated));
    }

    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (WaitingDeadlineSeconds < 0.0 && MatchState == EU09PvPMatchState::WaitingForPlayers)
    {
        WaitingDeadlineSeconds = Now + WaitingTimeoutSeconds;
        PhaseEndServerSeconds = WaitingDeadlineSeconds;
    }

    // Place in respective Prep Bay and enforce 4-layer PvP scrub
    const FVector BayLoc = (SlotIdx == 0) ? FVector(-1600.0, 0.0, 98.15) : FVector(+1600.0, 0.0, 98.15);
    const FRotator BayRot = (SlotIdx == 0) ? FRotator(0.f, 0.f, 0.f) : FRotator(0.f, 180.f, 0.f);
    Pawn->SetActorTransform(FTransform(BayRot, BayLoc), false, nullptr, ETeleportType::TeleportPhysics);
    if (auto* PC = Cast<APlayerController>(Pawn->GetController())) PC->SetControlRotation(BayRot);

    ScrubFighterForPvPAuthority(Pawn, true, false, Now);

    if (MatchState == EU09PvPMatchState::WaitingForPlayers && Slots[0].bAssigned && Slots[1].bAssigned
        && Slots[0].Pawn.IsValid() && Slots[1].Pawn.IsValid())
    {
        TransitionToPrepCountdown(Now);
    }
    else
    {
        SyncReplicatedState(Now);
    }

    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(GetWorld()))
    {
        U07->ReportInstanceMemberEvent(InstanceId, CharId, TEXT("connected"), DisconnectGraceSeconds, nullptr);
    }

    return true;
}

bool UU09PvPMatchSubsystem::TryReclaimDisconnectedPawn(AController* NewController, const FString& CharacterId)
{
    if (!NewController || CharacterId.IsEmpty() || !IsPvPWorldActive()) return false;
    const int32 SlotIdx = FindSlotIndexByCharId(CharacterId);
    if (SlotIdx == INDEX_NONE) return false;

    FU09PvPFighterSlot& Slot = Slots[SlotIdx];
    AU01Character* LivePawn = Slot.Pawn.Get();
    if (!LivePawn || LivePawn->IsActorBeingDestroyed() || !LivePawn->Vital || LivePawn->Vital->GetSnapshot().bDead)
    {
        return false;
    }

    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (MatchState != EU09PvPMatchState::Active && MatchState != EU09PvPMatchState::PrepCountdown)
    {
        return false;
    }

    // Possess the exact preserved live Pawn WITHOUT spawning a second pawn or healing!
    if (LivePawn->GetController() && LivePawn->GetController() != NewController)
    {
        LivePawn->GetController()->UnPossess();
    }
    NewController->Possess(LivePawn);
    if (auto* PC = Cast<APlayerController>(NewController))
    {
        PC->SetControlRotation(LivePawn->GetActorRotation());
        if (LivePawn->Combat)
        {
            LivePawn->Combat->SetControlPlaying(true);
        }
    }

    Slot.bDisconnected = false;
    Slot.DisconnectedAtSeconds = -1.0;
    Slot.DisconnectGraceDeadlineSeconds = -1.0;

    if (AU09PvPStateActor* S = GetOrCreateStateActor())
    {
        S->StatusBannerText = FString::Printf(TEXT("[KET NOI LAI] %s da quay lai tran dau!"), *Slot.Name);
    }
    SyncReplicatedState(Now);

    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(GetWorld()))
    {
        U07->ReportInstanceMemberEvent(InstanceId, CharacterId, TEXT("connected"), DisconnectGraceSeconds, nullptr);
    }

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("characterId"), CharacterId);
    J->SetNumberField(TEXT("hpPreserved"), LivePawn->Vital->GetSnapshot().HP);
    EmitPvPEvent(TEXT("FighterReconnected"), J);
    return true;
}

void UU09PvPMatchSubsystem::HandlePlayerLogout(AController* Exiting)
{
    if (!Exiting || !IsPvPWorldActive()) return;
    APawn* P = Exiting->GetPawn();
    int32 SlotIdx = FindSlotIndexByPawn(P);
    if (SlotIdx == INDEX_NONE)
    {
        if (const auto* U07 = GetActiveU07BackendForPvP(GetWorld()))
        {
            if (const auto* Sess = U07->FindServerSession(Exiting))
            {
                SlotIdx = FindSlotIndexByCharId(Sess->Snapshot.CharacterId);
            }
        }
    }
    if (SlotIdx == INDEX_NONE) return;

    FU09PvPFighterSlot& Slot = Slots[SlotIdx];
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    Slot.bDisconnected = true;
    Slot.DisconnectedAtSeconds = Now;
    Slot.DisconnectGraceDeadlineSeconds = Now + DisconnectGraceSeconds;

    if (AU09PvPStateActor* S = GetOrCreateStateActor())
    {
        S->StatusBannerText = FString::Printf(TEXT("[MAT KET NOI] %s (cho %.0fs grace) — Pawn giu nguyen tren san"), *Slot.Name, DisconnectGraceSeconds);
    }
    SyncReplicatedState(Now);

    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(GetWorld()))
    {
        U07->ReportInstanceMemberEvent(InstanceId, Slot.CharacterId, TEXT("disconnected"), DisconnectGraceSeconds, nullptr);
    }

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("characterId"), Slot.CharacterId);
    J->SetNumberField(TEXT("graceSeconds"), DisconnectGraceSeconds);
    EmitPvPEvent(TEXT("FighterDisconnectedGrace"), J);
}

void UU09PvPMatchSubsystem::TransitionToPrepCountdown(double Now)
{
    MatchState = EU09PvPMatchState::PrepCountdown;
    WaitingDeadlineSeconds = -1.0;
    PhaseEndServerSeconds = Now + PrepDurationSeconds;
    SetGatesOpen(false);

    for (int32 I = 0; I < 2; ++I)
    {
        if (AU01Character* P = Slots[I].Pawn.Get())
        {
            ScrubFighterForPvPAuthority(P, true, false, Now);
        }
    }

    if (AU09PvPStateActor* S = GetOrCreateStateActor())
    {
        S->StatusBannerText = FString::Printf(TEXT("[CHUAN BI 1v1] Chon nhanh & ky nang [K] (%.0fs) — Cam doi do PvE!"), PrepDurationSeconds);
    }
    SyncReplicatedState(Now);

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("instanceId"), InstanceId);
    J->SetNumberField(TEXT("prepSeconds"), PrepDurationSeconds);
    EmitPvPEvent(TEXT("PrepCountdownStarted"), J);
}

void UU09PvPMatchSubsystem::TransitionToActive(double Now)
{
    MatchState = EU09PvPMatchState::Active;
    ActiveStartServerSeconds = Now;
    PhaseEndServerSeconds = Now + MaxMatchDurationSeconds;

    // Close any open [K] prep state conceptually and scrub 100% of buffs/traps/shields before opening gates!
    for (int32 I = 0; I < 2; ++I)
    {
        if (AU01Character* P = Slots[I].Pawn.Get())
        {
            ScrubFighterForPvPAuthority(P, false, true, Now);
        }
    }
    SetGatesOpen(true);

    if (AU09PvPStateActor* S = GetOrCreateStateActor())
    {
        S->StatusBannerText = TEXT("[TRAN DAU 1v1 BAT DAU] Chuan hoa 1000 HP — Chien dau!");
    }
    SyncReplicatedState(Now);

    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(GetWorld()))
    {
        U07->ReportInstanceState(InstanceId, TEXT("Active"), nullptr, false, nullptr);
    }

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("instanceId"), InstanceId);
    J->SetNumberField(TEXT("maxMatchSeconds"), MaxMatchDurationSeconds);
    EmitPvPEvent(TEXT("MatchActive"), J);
}

bool UU09PvPMatchSubsystem::AdvancePhaseForTestAuthority(double Now)
{
    if (!IsPvPWorldActive()) return false;
    if (MatchState == EU09PvPMatchState::WaitingForPlayers && Slots[0].bAssigned && Slots[1].bAssigned)
    {
        TransitionToPrepCountdown(Now);
        return true;
    }
    if (MatchState == EU09PvPMatchState::PrepCountdown)
    {
        TransitionToActive(Now);
        return true;
    }
    return false;
}

void UU09PvPMatchSubsystem::ForceWaitingTimeoutCheckForTestAuthority(double Now)
{
    if (MatchState == EU09PvPMatchState::WaitingForPlayers)
    {
        WaitingDeadlineSeconds = Now;
        AfterBarrier(Now);
    }
}

bool UU09PvPMatchSubsystem::ForSubject(const AActor* Subject)
{
    if (!Subject || !Subject->GetWorld()) return false;
    const auto* PvP = Subject->GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>();
    if (!PvP || !PvP->IsPvPWorldActive()) return false;
    if (Subject->IsA<AU03Monster>()) return false;
    if (PvP->FindSlotIndexByPawn(Subject) != INDEX_NONE) return true;
    return Subject->IsA<AU01Character>();
}

bool UU09PvPMatchSubsystem::CanDamage(const AActor* Source, const AActor* Target)
{
    if (!Source || !Target || Source == Target || !Source->GetWorld()) return false;
    const auto* PvP = Source->GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>();
    if (!PvP || !PvP->IsMatchActiveNow()) return false;
    const int32 SrcIdx = PvP->FindSlotIndexByPawn(Source);
    const int32 TgtIdx = PvP->FindSlotIndexByPawn(Target);
    if (SrcIdx == INDEX_NONE || TgtIdx == INDEX_NONE || SrcIdx == TgtIdx) return false;

    const auto* SrcChar = Cast<AU01Character>(Source);
    const auto* TgtChar = Cast<AU01Character>(Target);
    if (!SrcChar || !TgtChar || !SrcChar->Vital || !TgtChar->Vital) return false;
    return !SrcChar->Vital->GetSnapshot().bDead && !TgtChar->Vital->GetSnapshot().bDead;
}

bool UU09PvPMatchSubsystem::ShouldPreservePawnOnDisconnect(const APawn* Pawn)
{
    if (!Pawn || !Pawn->GetWorld()) return false;
    const auto* PvP = Pawn->GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>();
    if (!PvP || !PvP->IsPvPWorldActive()) return false;
    if (PvP->MatchState != EU09PvPMatchState::Active) return false;
    const int32 Idx = PvP->FindSlotIndexByPawn(Pawn);
    if (Idx == INDEX_NONE) return false;
    const auto* Char = Cast<AU01Character>(Pawn);
    return Char && Char->Vital && !Char->Vital->GetSnapshot().bDead;
}

void UU09PvPMatchSubsystem::BeforeContacts(double At)
{
    bSimultaneousKOAtBarrier = false;
}

void UU09PvPMatchSubsystem::MarkSimultaneousKOAuthority(double At)
{
    bSimultaneousKOAtBarrier = true;
}

void UU09PvPMatchSubsystem::RecordConfirmedHitAuthority(AActor* SourceActor, AActor* TargetActor, const FDamageResult& Result, bool bWasInterrupted)
{
    if (!IsMatchActiveNow()) return;
    const int32 SrcIdx = FindSlotIndexByPawn(SourceActor);
    const int32 TgtIdx = FindSlotIndexByPawn(TargetActor);
    if (SrcIdx != INDEX_NONE)
    {
        Slots[SrcIdx].DamageDealt += FMath::Max(0, Result.Damage);
        if (bWasInterrupted) ++Slots[SrcIdx].InterruptsCount;
    }
    if (TgtIdx != INDEX_NONE)
    {
        Slots[TgtIdx].DamageTaken += FMath::Max(0, Result.Damage);
        if (Result.Defense == uint8(AnimeMMORPG::U03::EDefense::Block)) ++Slots[TgtIdx].BlocksCount;
        else if (Result.Defense == uint8(AnimeMMORPG::U03::EDefense::Parry)) ++Slots[TgtIdx].ParriesCount;
    }
}

void UU09PvPMatchSubsystem::HandleFighterDefeated(AActor* DefeatedActor, AActor* /*KillerActor*/, double Now)
{
    if (MatchState != EU09PvPMatchState::Active) return;
    const int32 DeadIdx = FindSlotIndexByPawn(DefeatedActor);
    if (DeadIdx == INDEX_NONE) return;
    // Note: Do NOT immediately finalize here inside ResolveHit loop because SimultaneousKO at the same barrier
    // finishes checking both fighters right after the ResolveHit loop in DrainAt -> AfterBarrier(Stop)!
    SyncReplicatedState(Now);
}

bool UU09PvPMatchSubsystem::TryApplyPrepBuildSwitch(AU01Character* Fighter, ESpecTag NewSpec, const TArray<uint32>& NewSlots, FString& OutErrorCode)
{
    OutErrorCode.Empty();
    if (!Fighter || !Fighter->HasAuthority() || !Fighter->Combat)
    {
        OutErrorCode = TEXT("ERR_FORBIDDEN_IN_PVP");
        return false;
    }
    if (!IsPvPWorldActive() || MatchState != EU09PvPMatchState::PrepCountdown)
    {
        OutErrorCode = TEXT("ERR_FORBIDDEN_IN_PVP");
        if (Fighter->Progress) Fighter->Progress->PushErrorBannerAuthority(OutErrorCode, FString(), EErrorSeverity::Error);
        return false;
    }

    const int32 SlotIdx = FindSlotIndexByPawn(Fighter);
    if (SlotIdx == INDEX_NONE)
    {
        OutErrorCode = TEXT("ERR_FORBIDDEN_IN_PVP");
        return false;
    }

    const EProfession Prof = static_cast<EProfession>(Fighter->Combat->GetU06Loadout().Profession);
    FString Reason;
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (!Fighter->Combat->ApplyTemporaryPvPPrepBuild(Prof, NewSpec, NewSlots, Now, Reason))
    {
        OutErrorCode = TEXT("ERR_FORBIDDEN_IN_PVP");
        if (Fighter->Progress) Fighter->Progress->PushErrorBannerAuthority(OutErrorCode, Reason, EErrorSeverity::Error);
        return false;
    }
    Fighter->Combat->SetRuleSetAuthority(ERuleSet::PvP);
    Fighter->Combat->SetSafeZoneAuthority(true);
    Fighter->Combat->SetInActiveMatchAuthority(false);
    if (Fighter->Progress) Fighter->Progress->RefreshEffectiveVitalStats(false);
    return true;
}

bool UU09PvPMatchSubsystem::RequestForfeitAuthority(AU01Character* Fighter, double Now)
{
    if (!Fighter || !Fighter->HasAuthority()) return false;
    if (MatchState != EU09PvPMatchState::Active && MatchState != EU09PvPMatchState::PrepCountdown) return false;
    const int32 ForfeiterIdx = FindSlotIndexByPawn(Fighter);
    if (ForfeiterIdx == INDEX_NONE) return false;

    const int32 WinnerIdx = 1 - ForfeiterIdx;
    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(GetWorld()))
    {
        U07->ReportInstanceMemberEvent(InstanceId, Slots[ForfeiterIdx].CharacterId, TEXT("forfeited"), 0.0, nullptr);
    }

    if (ForfeiterIdx == 0)
        FinalizeMatchWithOutcome(EU09PvPMatchOutcome::Loss_Forfeit, EU09PvPMatchOutcome::Win_Forfeit, BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_Forfeit), Now);
    else
        FinalizeMatchWithOutcome(EU09PvPMatchOutcome::Win_Forfeit, EU09PvPMatchOutcome::Loss_Forfeit, BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_Forfeit), Now);
    return true;
}

void UU09PvPMatchSubsystem::FinalizeMatchWithOutcome(
    EU09PvPMatchOutcome OutcomeA,
    EU09PvPMatchOutcome OutcomeB,
    const FString& ReasonLabel,
    double Now)
{
    if (MatchState == EU09PvPMatchState::Finished || MatchState == EU09PvPMatchState::Closing) return;

    const double MatchDur = ActiveStartServerSeconds > 0.0 ? FMath::Max(0.0, Now - ActiveStartServerSeconds) : 0.0;
    MatchState = EU09PvPMatchState::Finished;
    PhaseEndServerSeconds = Now + ResultDisplaySeconds;
    SetGatesOpen(false);

    // Clear active match & combat locks on any surviving pawns
    for (int32 I = 0; I < 2; ++I)
    {
        if (AU01Character* P = Slots[I].Pawn.Get())
        {
            if (P->Combat)
            {
                P->Combat->SetInActiveMatchAuthority(false);
                P->Combat->SetSafeZoneAuthority(true);
            }
        }
    }

    const EU09PvPMatchOutcome Outcomes[2] = { OutcomeA, OutcomeB };
    FString WinnerCharId;
    FString WinnerName = TEXT("Hoa");
    for (int32 I = 0; I < 2; ++I)
    {
        if (Outcomes[I] == EU09PvPMatchOutcome::Win_KO || Outcomes[I] == EU09PvPMatchOutcome::Win_TimeoutHP
            || Outcomes[I] == EU09PvPMatchOutcome::Win_Forfeit || Outcomes[I] == EU09PvPMatchOutcome::Win_DisconnectTimeout)
        {
            WinnerCharId = Slots[I].CharacterId;
            WinnerName = Slots[I].Name;
            break;
        }
    }

    AU09PvPStateActor* State = GetOrCreateStateActor();
    if (State) State->FighterResults.Empty();

    for (int32 I = 0; I < 2; ++I)
    {
        if (!Slots[I].bAssigned) continue;
        FU09PvPResultSummary Summary;
        Summary.InstanceId = InstanceId;
        Summary.Outcome = Outcomes[I];
        Summary.WinnerCharacterId = WinnerCharId;
        Summary.WinnerName = WinnerName;
        Summary.ReasonLabel = ReasonLabel;
        Summary.MatchDurationSeconds = MatchDur;
        Summary.DamageDealt = Slots[I].DamageDealt;
        Summary.DamageTaken = Slots[I].DamageTaken;
        Summary.BlocksCount = Slots[I].BlocksCount;
        Summary.ParriesCount = Slots[I].ParriesCount;
        Summary.InterruptsCount = Slots[I].InterruptsCount;
        Summary.RewardXp = FU09Catalog::GetPvPRewardXp(Outcomes[I]);

        if (State)
        {
            FU09PvPClientResultRep Rep;
            Rep.CharacterId = Slots[I].CharacterId;
            Rep.Summary = Summary;
            State->FighterResults.Add(Rep);
        }
        CommitPvPRewardIdempotent(I, Outcomes[I], Summary);
    }

    if (State)
    {
        State->StatusBannerText = FString::Printf(TEXT("[KET THUC 1v1] %s (%s)"), *WinnerName, *ReasonLabel);
    }
    SyncReplicatedState(Now);

    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(GetWorld()))
    {
        auto J = MakeShared<FJsonObject>();
        J->SetStringField(TEXT("mode"), TEXT("pvp_1v1"));
        J->SetStringField(TEXT("winnerCharacterId"), WinnerCharId);
        J->SetStringField(TEXT("reason"), ReasonLabel);
        J->SetNumberField(TEXT("durationSeconds"), MatchDur);
        U07->ReportInstanceState(InstanceId, TEXT("Completed"), J, false, nullptr);
    }

    auto LogJ = MakeShared<FJsonObject>();
    LogJ->SetStringField(TEXT("instanceId"), InstanceId);
    LogJ->SetStringField(TEXT("winnerCharacterId"), WinnerCharId);
    LogJ->SetStringField(TEXT("reason"), ReasonLabel);
    LogJ->SetNumberField(TEXT("outcomeA"), static_cast<int32>(OutcomeA));
    LogJ->SetNumberField(TEXT("outcomeB"), static_cast<int32>(OutcomeB));
    EmitPvPEvent(TEXT("MatchFinished"), LogJ);
}

void UU09PvPMatchSubsystem::CommitPvPRewardIdempotent(int32 SlotIdx, EU09PvPMatchOutcome Outcome, const FU09PvPResultSummary& Summary)
{
    const FString IdemKey = FU09Catalog::BuildPvPResultIdempotencyKey(InstanceId, Slots[SlotIdx].CharacterId);
    if (CommittedResultKeys.Contains(IdemKey)) return;
    CommittedResultKeys.Add(IdemKey);

    if (Summary.RewardXp <= 0) return;

    AU01Character* Pawn = Slots[SlotIdx].Pawn.Get();
    UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(GetWorld());
    if (U07 && Pawn)
    {
        APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
        if (PC && U07->HasHydratedSession(PC))
        {
            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<UU09PvPMatchSubsystem> WeakThis(this);
            U07->CommitServerRewardGrant(
                PC,
                IdemKey,
                0,
                FString(),
                0,
                Summary.RewardXp,
                TEXT("u09_pvp_1v1_result"),
                [WeakU07, WeakPC, WeakThis, SlotIdx](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError&)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                    {
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, false);
                    }
                    if (bOk && WeakThis.IsValid() && WeakThis->Slots[SlotIdx].bHasOriginalSnapshot)
                    {
                        WeakThis->Slots[SlotIdx].OriginalSnapshot.Level = Rec.Level;
                        WeakThis->Slots[SlotIdx].OriginalSnapshot.XP = Rec.XP;
                        WeakThis->Slots[SlotIdx].OriginalSnapshot.SkillPointsUnspent = Rec.SkillPointsUnspent;
                        WeakThis->Slots[SlotIdx].OriginalSnapshot.StateVersion = Rec.StateVersion;
                    }
                });
            return;
        }
    }

    // Local / offline fallback: keep OriginalSnapshot XP synced without touching PvE gear/ranks
    if (Slots[SlotIdx].bHasOriginalSnapshot)
    {
        FU07CharacterSnapshot& S = Slots[SlotIdx].OriginalSnapshot;
        S.XP += static_cast<int32>(Summary.RewardXp);
        while (S.Level < FU08PvECatalog::ClosedTestLevelCap)
        {
            const int32 Need = FU08PvECatalog::XpToNextLevel(S.Level);
            if (Need <= 0 || S.XP < Need) break;
            S.XP -= Need;
            ++S.Level;
            ++S.SkillPointsUnspent;
        }
        if (S.Level >= FU08PvECatalog::ClosedTestLevelCap) S.XP = 0;
        ++S.StateVersion;
    }
}

bool UU09PvPMatchSubsystem::RestoreValidPvEStateAuthority(AU01Character* Fighter, double Now)
{
    if (!Fighter || !Fighter->HasAuthority()) return false;
    const int32 SlotIdx = FindSlotIndexByPawn(Fighter);
    if (SlotIdx == INDEX_NONE) return false;

    FU09PvPFighterSlot& Slot = Slots[SlotIdx];
    if (Slot.bRestoredToPvE) return true;

    UWorld* W = GetWorld();
    if (W)
    {
        if (auto* CW = W->GetSubsystem<UU02CollisionWorld>())
        {
            CW->RevokeAllForBuildSwitch(Fighter->NetworkPawnId, Now);
        }
    }
    if (Fighter->Combat)
    {
        Fighter->Combat->SetInActiveMatchAuthority(false);
        Fighter->Combat->SetSafeZoneAuthority(true);
        Fighter->Combat->ScrubAllEffectsAndResetForPvP(Now);
        Fighter->Combat->SetRuleSetAuthority(ERuleSet::PvE);
        if (Slot.OriginalSlots.Num() == 8)
        {
            FString DummyReason;
            const uint64 Rev = Slot.bHasOriginalSnapshot ? static_cast<uint64>(FMath::Max(1, Slot.OriginalSnapshot.BuildRevision)) : 1ull;
            Fighter->Combat->HydrateLoadoutFromPersistence(Slot.OriginalProf, Slot.OriginalSpec, Slot.OriginalSlots, Rev, Now, DummyReason);
        }
    }
    if (Fighter->Vital)
    {
        Fighter->Vital->ClearShieldsForBuildSwitch(Now);
        if (Fighter->Vital->GetSnapshot().bDead)
        {
            const uint64 Gen = Fighter->Combat ? Fighter->Combat->GetCombatSnapshot().LifeGeneration : 1ull;
            Fighter->Vital->ReviveAtFractionAuthority(Gen, 1.0, Now);
        }
    }
    if (Fighter->GetU01Movement())
    {
        Fighter->GetU01Movement()->ResetEncounterMotor();
        Fighter->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated, false);
    }

    if (Fighter->Progress && Slot.bHasOriginalSnapshot)
    {
        // Always hydrate from preserved OriginalSnapshot (merged with latest persisted XP/StateVersion from ServerSession if available)
        FU07CharacterSnapshot RestoreSnap = Slot.OriginalSnapshot;
        if (UU07BackendSubsystem* U07 = GetActiveU07BackendForPvP(W))
        {
            if (APlayerController* PC = Cast<APlayerController>(Fighter->GetController()))
            {
                if (const auto* Sess = U07->FindServerSession(PC))
                {
                    RestoreSnap.Level = Sess->Snapshot.Level;
                    RestoreSnap.XP = Sess->Snapshot.XP;
                    RestoreSnap.SkillPointsUnspent = Sess->Snapshot.SkillPointsUnspent;
                    RestoreSnap.StateVersion = Sess->Snapshot.StateVersion;
                }
            }
        }
        Fighter->Progress->HydrateFromSnapshot(RestoreSnap, true, false);
    }
    else if (Fighter->Progress)
    {
        Fighter->Progress->RefreshEffectiveVitalStats(false);
    }

    if (W)
    {
        if (auto* CW = W->GetSubsystem<UU02CollisionWorld>())
        {
            CW->RebaseResetSubject(Fighter);
        }
    }

    Slot.bRestoredToPvE = true;

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("characterId"), Slot.CharacterId);
    J->SetNumberField(TEXT("restoredMaxHP"), Fighter->Vital ? Fighter->Vital->GetSnapshot().MaxHP : 0);
    J->SetNumberField(TEXT("restoredRuleSet"), Fighter->Combat ? Fighter->Combat->GetU06Loadout().RuleSet : 0);
    EmitPvPEvent(TEXT("FighterRestoredToValidPvE"), J);
    return true;
}

bool UU09PvPMatchSubsystem::HandleReturnToHubRequest(AU01Character* Fighter, double Now)
{
    if (!Fighter || !Fighter->HasAuthority()) return false;
    if (MatchState != EU09PvPMatchState::Finished && MatchState != EU09PvPMatchState::Closing) return false;
    const bool bOk = RestoreValidPvEStateAuthority(Fighter, Now);
    if (Slots[0].bRestoredToPvE && Slots[1].bRestoredToPvE)
    {
        MatchState = EU09PvPMatchState::Closing;
        SyncReplicatedState(Now);
    }
    return bOk;
}

void UU09PvPMatchSubsystem::AfterBarrier(double At)
{
    if (!IsPvPWorldActive()) return;

    if (MatchState == EU09PvPMatchState::WaitingForPlayers)
    {
        if (WaitingDeadlineSeconds > 0.0 && At >= WaitingDeadlineSeconds
            && (!Slots[0].bAssigned || !Slots[1].bAssigned))
        {
            FinalizeMatchWithOutcome(
                Slots[0].bAssigned ? EU09PvPMatchOutcome::Canceled_NoShow : EU09PvPMatchOutcome::None,
                Slots[1].bAssigned ? EU09PvPMatchOutcome::Canceled_NoShow : EU09PvPMatchOutcome::None,
                BuildPvPReasonLabel(EU09PvPMatchOutcome::Canceled_NoShow),
                At);
            return;
        }
    }
    else if (MatchState == EU09PvPMatchState::PrepCountdown)
    {
        if (At >= PhaseEndServerSeconds)
        {
            TransitionToActive(At);
            return;
        }
    }
    else if (MatchState == EU09PvPMatchState::Active)
    {
        AU01Character* PA = Slots[0].Pawn.Get();
        AU01Character* PB = Slots[1].Pawn.Get();
        const bool bDeadA = PA && PA->Vital && PA->Vital->GetSnapshot().bDead;
        const bool bDeadB = PB && PB->Vital && PB->Vital->GetSnapshot().bDead;

        if (bSimultaneousKOAtBarrier || (bDeadA && bDeadB))
        {
            bSimultaneousKOAtBarrier = false;
            FinalizeMatchWithOutcome(
                EU09PvPMatchOutcome::Draw_SimultaneousKO,
                EU09PvPMatchOutcome::Draw_SimultaneousKO,
                BuildPvPReasonLabel(EU09PvPMatchOutcome::Draw_SimultaneousKO),
                At);
            return;
        }
        if (bDeadA && !bDeadB)
        {
            FinalizeMatchWithOutcome(
                EU09PvPMatchOutcome::Loss_KO,
                EU09PvPMatchOutcome::Win_KO,
                BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_KO),
                At);
            return;
        }
        if (bDeadB && !bDeadA)
        {
            FinalizeMatchWithOutcome(
                EU09PvPMatchOutcome::Win_KO,
                EU09PvPMatchOutcome::Loss_KO,
                BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_KO),
                At);
            return;
        }

        // Disconnect grace timeout check (45s)
        for (int32 I = 0; I < 2; ++I)
        {
            if (Slots[I].bAssigned && Slots[I].bDisconnected && Slots[I].DisconnectGraceDeadlineSeconds > 0.0
                && At >= Slots[I].DisconnectGraceDeadlineSeconds)
            {
                if (I == 0)
                {
                    FinalizeMatchWithOutcome(
                        EU09PvPMatchOutcome::Loss_DisconnectTimeout,
                        EU09PvPMatchOutcome::Win_DisconnectTimeout,
                        BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_DisconnectTimeout),
                        At);
                }
                else
                {
                    FinalizeMatchWithOutcome(
                        EU09PvPMatchOutcome::Win_DisconnectTimeout,
                        EU09PvPMatchOutcome::Loss_DisconnectTimeout,
                        BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_DisconnectTimeout),
                        At);
                }
                return;
            }
        }

        // Max match duration 300s timeout check (HP% tiebreaker)
        if (PhaseEndServerSeconds > 0.0 && At >= PhaseEndServerSeconds)
        {
            const double FracA = (PA && PA->Vital && PA->Vital->GetSnapshot().MaxHP > 0)
                ? double(PA->Vital->GetSnapshot().HP) / double(PA->Vital->GetSnapshot().MaxHP) : 0.0;
            const double FracB = (PB && PB->Vital && PB->Vital->GetSnapshot().MaxHP > 0)
                ? double(PB->Vital->GetSnapshot().HP) / double(PB->Vital->GetSnapshot().MaxHP) : 0.0;

            if (FMath::Abs(FracA - FracB) <= 1.e-6)
            {
                FinalizeMatchWithOutcome(
                    EU09PvPMatchOutcome::Draw_Timeout,
                    EU09PvPMatchOutcome::Draw_Timeout,
                    BuildPvPReasonLabel(EU09PvPMatchOutcome::Draw_Timeout),
                    At);
            }
            else if (FracA > FracB)
            {
                FinalizeMatchWithOutcome(
                    EU09PvPMatchOutcome::Win_TimeoutHP,
                    EU09PvPMatchOutcome::Loss_TimeoutHP,
                    BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_TimeoutHP),
                    At);
            }
            else
            {
                FinalizeMatchWithOutcome(
                    EU09PvPMatchOutcome::Loss_TimeoutHP,
                    EU09PvPMatchOutcome::Win_TimeoutHP,
                    BuildPvPReasonLabel(EU09PvPMatchOutcome::Win_TimeoutHP),
                    At);
            }
            return;
        }
    }
    else if (MatchState == EU09PvPMatchState::Finished)
    {
        if (PhaseEndServerSeconds > 0.0 && At >= PhaseEndServerSeconds)
        {
            for (int32 I = 0; I < 2; ++I)
            {
                if (AU01Character* P = Slots[I].Pawn.Get())
                {
                    RestoreValidPvEStateAuthority(P, At);
                }
            }
            MatchState = EU09PvPMatchState::Closing;
        }
    }

    SyncReplicatedState(At);
}

void UU09PvPMatchSubsystem::SyncReplicatedState(double /*Now*/)
{
    UWorld* W = GetWorld();
    if (!W || W->GetNetMode() == NM_Client) return;

    AU09PvPStateActor* State = GetOrCreateStateActor();
    if (!State) return;

    State->InstanceId = InstanceId;
    State->MatchState = MatchState;
    State->PhaseEndServerSeconds = PhaseEndServerSeconds;

    auto FillFighter = [](const FU09PvPFighterSlot& Src, FU09PvPFighterRep& Out)
    {
        Out.CharacterId = Src.CharacterId;
        Out.Name = Src.Name;
        Out.bDisconnected = Src.bDisconnected;
        Out.DisconnectGraceEndServerSeconds = Src.DisconnectGraceDeadlineSeconds;
        if (const AU01Character* P = Src.Pawn.Get())
        {
            if (P->Combat) Out.Profession = P->Combat->GetU06Loadout().Profession;
            if (P->Vital)
            {
                const auto V = P->Vital->GetSnapshot();
                Out.HP = V.HP;
                Out.MaxHP = V.MaxHP;
                Out.bDead = V.bDead;
            }
        }
    };

    FillFighter(Slots[0], State->FighterA);
    FillFighter(Slots[1], State->FighterB);
    State->ForceNetUpdate();
}

void UU09PvPMatchSubsystem::EmitPvPEvent(const TCHAR* EventName, const TSharedRef<FJsonObject>& Payload) const
{
    Payload->SetStringField(TEXT("event"), EventName);
    Payload->SetNumberField(TEXT("worldSeconds"), GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    FString Out;
    FJsonSerializer::Serialize(Payload, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out));
    UE_LOG(LogU09PvP, Display, TEXT("U09_PVP_EVENT %s"), *Out);
}
