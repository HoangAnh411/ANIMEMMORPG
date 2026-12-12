#include "U06SparringArena.h"
#include "U06KiemVuCatalog.h"
#include "U06CoXaCatalog.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U03/U03Encounter.h"
#include "U03/U03TelegraphComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogU06Sparring, Log, All);

AU06SafeZoneVolume::AU06SafeZoneVolume()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SafeZoneRoot"));
}

void AU06SafeZoneVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU06SafeZoneVolume, HalfExtents);
    DOREPLIFETIME(AU06SafeZoneVolume, LabelText);
    DOREPLIFETIME(AU06SafeZoneVolume, bZoneActive);
}

void AU06SafeZoneVolume::BeginPlay()
{
    Super::BeginPlay();
    UpdateVisuals();
}

void AU06SafeZoneVolume::ConfigureZone(const FVector& InHalfExtents, const FString& InLabel)
{
    HalfExtents = InHalfExtents;
    LabelText = InLabel;
    UpdateVisuals();
    ForceNetUpdate();
}

void AU06SafeZoneVolume::SetZoneActive(bool bInActive)
{
    if (bZoneActive == bInActive) return;
    bZoneActive = bInActive;
    UpdateVisuals();
    ForceNetUpdate();
}

bool AU06SafeZoneVolume::ContainsLocation(const FVector& WorldPos) const
{
    const FVector Delta = (WorldPos - GetActorLocation()).GetAbs();
    return Delta.X <= HalfExtents.X && Delta.Y <= HalfExtents.Y && Delta.Z <= HalfExtents.Z;
}

void AU06SafeZoneVolume::UpdateVisuals()
{
    if (GetNetMode() == NM_DedicatedServer || !GetWorld()) return;
    if (!PerimeterTelegraph)
    {
        PerimeterTelegraph = NewObject<UU03TelegraphComponent>(this);
        PerimeterTelegraph->RegisterComponentWithWorld(GetWorld());
    }
    if (!bZoneActive)
    {
        PerimeterTelegraph->SetSegments(TArray<FU03TelegraphSegment>());
    }
    else
    {
        const FVector FeetCenter(GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z - 92.0);
        PerimeterTelegraph->SetSegments(UU03TelegraphComponent::BoxSegments(
            FeetCenter, 0., FVector(0., 0., 12.), FVector(HalfExtents.X, HalfExtents.Y, 12.), 2.2f, true));
    }
    if (!LabelComponent)
    {
        LabelComponent = NewObject<UTextRenderComponent>(this);
        LabelComponent->SetupAttachment(RootComponent);
        LabelComponent->SetRelativeLocation(FVector(0., 0., 220.));
        LabelComponent->SetHorizontalAlignment(EHTA_Center);
        LabelComponent->SetWorldSize(24.f);
        LabelComponent->SetTextRenderColor(FColor(140, 255, 200));
        LabelComponent->RegisterComponent();
    }
    if (LabelComponent)
    {
        LabelComponent->SetVisibility(bZoneActive);
        LabelComponent->SetText(FText::FromString(LabelText));
    }
}

void AU06SafeZoneVolume::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() != NM_DedicatedServer) UpdateVisuals();
    if (!HasAuthority()) return;

    // Collect all Safe Zones in this world once so multiple zones compose cleanly as a union.
    TArray<AU06SafeZoneVolume*> ActiveZones;
    for (TActorIterator<AU06SafeZoneVolume> It(GetWorld()); It; ++It)
    {
        if (*It && It->IsZoneActive()) ActiveZones.Add(*It);
    }
    // Only the first active SafeZone updates pawns to avoid redundant per-frame overwrites.
    if (ActiveZones.IsEmpty() || ActiveZones[0] != this) return;

    const AU06SparringArena* Arena = AU06SparringArena::GetActive(GetWorld());
    const bool bArenaFighting = Arena && Arena->GetSnapshot().State == uint8(EU06SparringState::Active);

    for (TActorIterator<AU01Character> It(GetWorld()); It; ++It)
    {
        AU01Character* Pawn = *It;
        if (!Pawn || Pawn->IsA<AU03Monster>() || !Pawn->Combat) continue;
        bool bInsideAny = false;
        if (!bArenaFighting)
        {
            const FVector Pos = Pawn->GetActorLocation();
            for (const AU06SafeZoneVolume* Z : ActiveZones)
            {
                if (Z->ContainsLocation(Pos)) { bInsideAny = true; break; }
            }
        }
        Pawn->Combat->SetSafeZoneAuthority(bInsideAny);
    }
}

AU06SparringArena::AU06SparringArena()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(false);
}

void AU06SparringArena::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU06SparringArena, Snapshot);
    DOREPLIFETIME(AU06SparringArena, ArenaCenter);
}

AU06SparringArena* AU06SparringArena::GetActive(const UWorld* World)
{
    if (!World) return nullptr;
    for (TActorIterator<AU06SparringArena> It(const_cast<UWorld*>(World)); It; ++It)
        if (*It && !It->IsActorBeingDestroyed()) return *It;
    return nullptr;
}

AU06SparringArena* AU06SparringArena::ForSubject(const AActor* Subject)
{
    if (!Subject || !Subject->GetWorld()) return nullptr;
    AU06SparringArena* Arena = GetActive(Subject->GetWorld());
    if (!Arena) return nullptr;
    if (Arena->Snapshot.FighterA == Subject || Arena->Snapshot.FighterB == Subject) return Arena;
    return nullptr;
}

bool AU06SparringArena::CanDamage(const AActor* Source, const AActor* Target)
{
    if (!Source || !Target || Source == Target) return false;
    AU06SparringArena* Arena = ForSubject(Source);
    if (!Arena || Arena != ForSubject(Target)) return false;
    if (Arena->Snapshot.State != uint8(EU06SparringState::Active)) return false;
    return (Source == Arena->Snapshot.FighterA && Target == Arena->Snapshot.FighterB)
        || (Source == Arena->Snapshot.FighterB && Target == Arena->Snapshot.FighterA);
}

FTransform AU06SparringArena::SpawnTransformA() const
{
    return FTransform(FRotator(0., 0., 0.), ArenaCenter + FVector(-500., 0., 0.));
}

FTransform AU06SparringArena::SpawnTransformB() const
{
    return FTransform(FRotator(0., 180., 0.), ArenaCenter + FVector(500., 0., 0.));
}

void AU06SparringArena::InitializeArena(const FVector& InCenter, AnimeMMORPG::U06::ERuleSet InitialRuleSet)
{
    check(HasAuthority());
    ArenaCenter = InCenter;
    Snapshot.State = uint8(EU06SparringState::Staging);
    Snapshot.RuleSet = uint8(InitialRuleSet);
    Snapshot.RoundNumber = 0;
    Snapshot.WinnerPawnId.Invalidate();
    Snapshot.WinnerLabel.Reset();
    Snapshot.StatusNotice = TEXT("Khu An Toan Luyen Dau 1v1: Nhan [K] de doi Nghe/Bien Thuc/PvE-PvP.");

    if (!StagingSafeZone)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        StagingSafeZone = GetWorld()->SpawnActor<AU06SafeZoneVolume>(AU06SafeZoneVolume::StaticClass(), FTransform(ArenaCenter), Params);
        if (StagingSafeZone)
        {
            StagingSafeZone->ConfigureZone(FVector(900., 700., 260.), TEXT("[ KHU AN TOAN - LUYEN DAU 1v1 | NHAN K ]"));
            StagingSafeZone->SetZoneActive(true);
        }
    }
    ForceNetUpdate();
    LogSparringEvent(TEXT("ArenaInitialized"), GetWorld()->GetTimeSeconds());
}

void AU06SparringArena::RegisterFighter(AU01Character* Pawn)
{
    if (!HasAuthority() || !Pawn) return;
    const double Now = GetWorld()->GetTimeSeconds();
    bool bIsSecond = false;
    if (!Snapshot.FighterA || Snapshot.FighterA == Pawn)
    {
        Snapshot.FighterA = Pawn;
    }
    else if (!Snapshot.FighterB || Snapshot.FighterB == Pawn)
    {
        Snapshot.FighterB = Pawn;
        bIsSecond = true;
    }
    else
    {
        return;
    }

    const FTransform SpawnX = bIsSecond ? SpawnTransformB() : SpawnTransformA();
    Pawn->SetActorTransform(SpawnX, false, nullptr, ETeleportType::TeleportPhysics);
    if (auto* PC = Cast<APlayerController>(Pawn->GetController())) PC->SetControlRotation(SpawnX.Rotator());
    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>()) W->RebaseResetSubject(Pawn);

    if (Pawn->Combat)
    {
        Pawn->Combat->SetRuleSetAuthority(static_cast<AnimeMMORPG::U06::ERuleSet>(Snapshot.RuleSet));
        Pawn->Combat->SetSafeZoneAuthority(Snapshot.State != uint8(EU06SparringState::Active));
        Pawn->Combat->SetInActiveMatchAuthority(Snapshot.State == uint8(EU06SparringState::Active));
        Pawn->Combat->ClearCombatTimerForStaging();
        // Default FighterB to Co Xa so 2-player Sparring opens immediately as Kiem Vu vs Co Xa
        // (unless the pawn was hydrated from authoritative U07 persistence).
        if (bIsSecond && Snapshot.State == uint8(EU06SparringState::Staging) && !Pawn->U07Identity.bHasPersistenceIdentity)
        {
            FString Reason;
            Pawn->Combat->ApplyBuildSwitchClean(
                AnimeMMORPG::U06::EProfession::CoXa,
                AnimeMMORPG::U06::ESpecTag::Base,
                AnimeMMORPG::U06::DefaultCoXaSlots(AnimeMMORPG::U06::ESpecTag::Base),
                Now,
                Reason);
            Pawn->Combat->ClearCombatTimerForStaging();
        }
    }
    ForceNetUpdate();
    LogSparringEvent(bIsSecond ? TEXT("FighterBRegistered") : TEXT("FighterARegistered"), Now);
}

void AU06SparringArena::UnregisterFighter(AController* Exiting)
{
    if (!HasAuthority() || !Exiting) return;
    bool bChanged = false;
    if (Snapshot.FighterA && Snapshot.FighterA->GetController() == Exiting) { Snapshot.FighterA = nullptr; bChanged = true; }
    if (Snapshot.FighterB && Snapshot.FighterB->GetController() == Exiting) { Snapshot.FighterB = nullptr; bChanged = true; }
    if (bChanged)
    {
        Snapshot.State = uint8(EU06SparringState::Staging);
        Snapshot.StatusNotice = TEXT("Doi thu da roi tran - quay ve Khu An Toan.");
        if (StagingSafeZone) StagingSafeZone->SetZoneActive(true);
        SyncFighterAuthorities(false, true);
        ForceNetUpdate();
        LogSparringEvent(TEXT("FighterUnregistered"), GetWorld()->GetTimeSeconds());
    }
}

void AU06SparringArena::SyncFighterAuthorities(bool bInMatch, bool bInSafeZone)
{
    const auto Rule = static_cast<AnimeMMORPG::U06::ERuleSet>(Snapshot.RuleSet);
    for (AU01Character* F : { Snapshot.FighterA.Get(), Snapshot.FighterB.Get() })
    {
        if (!F || !F->Combat) continue;
        F->Combat->SetRuleSetAuthority(Rule);
        F->Combat->SetInActiveMatchAuthority(bInMatch);
        F->Combat->SetSafeZoneAuthority(bInSafeZone);
    }
}

bool AU06SparringArena::SetRuleSet(AnimeMMORPG::U06::ERuleSet NewRuleSet)
{
    if (!HasAuthority()) return false;
    if (Snapshot.State == uint8(EU06SparringState::Active))
    {
        Snapshot.StatusNotice = TEXT("Khong the doi Ruleset PvE/PvP khi hiep dau dang dien ra.");
        ForceNetUpdate();
        return false;
    }
    Snapshot.RuleSet = uint8(NewRuleSet);
    Snapshot.StatusNotice = (NewRuleSet == AnimeMMORPG::U06::ERuleSet::PvP)
        ? TEXT("Da chuyen Ruleset sang PvP (ap dung PvPOverride tuong minh).")
        : TEXT("Da chuyen Ruleset sang PvE (thong so goc).");
    SyncFighterAuthorities(false, true);
    ForceNetUpdate();
    LogSparringEvent(TEXT("RuleSetChanged"), GetWorld()->GetTimeSeconds());
    return true;
}

bool AU06SparringArena::StartRound(double At)
{
    if (!HasAuthority()) return false;
    if (!Snapshot.FighterA || !Snapshot.FighterB)
    {
        Snapshot.StatusNotice = TEXT("Can du 2 nguoi choi (A & B) de bat dau Luyen dau 1v1.");
        ForceNetUpdate();
        return false;
    }
    auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>();
    if (W) W->DrainAt(At);

    for (AU01Character* F : { Snapshot.FighterA.Get(), Snapshot.FighterB.Get() })
    {
        if (W) W->RevokeAllForBuildSwitch(F->NetworkPawnId, At);
        if (F->Combat) F->Combat->ResetEncounterCombat(At);
        F->GetU01Movement()->ResetEncounterMotor();
        F->SetControlLocked(false);
        if (F->Combat) F->Combat->SetControlPlaying(true);
    }

    const FTransform XA = SpawnTransformA();
    const FTransform XB = SpawnTransformB();
    Snapshot.FighterA->SetActorTransform(XA, false, nullptr, ETeleportType::TeleportPhysics);
    Snapshot.FighterB->SetActorTransform(XB, false, nullptr, ETeleportType::TeleportPhysics);
    if (auto* PCA = Cast<APlayerController>(Snapshot.FighterA->GetController())) PCA->SetControlRotation(XA.Rotator());
    if (auto* PCB = Cast<APlayerController>(Snapshot.FighterB->GetController())) PCB->SetControlRotation(XB.Rotator());
    if (W)
    {
        W->RebaseResetSubject(Snapshot.FighterA);
        W->RebaseResetSubject(Snapshot.FighterB);
    }

    ++Snapshot.RoundNumber;
    Snapshot.State = uint8(EU06SparringState::Active);
    Snapshot.WinnerPawnId.Invalidate();
    Snapshot.WinnerLabel.Reset();
    Snapshot.StatusNotice = FString::Printf(TEXT("Hiep %u BAT DAU (%s) - Khoa doi nghe!"),
        Snapshot.RoundNumber, Snapshot.RuleSet == uint8(AnimeMMORPG::U06::ERuleSet::PvP) ? TEXT("PvP") : TEXT("PvE"));

    if (StagingSafeZone) StagingSafeZone->SetZoneActive(false);
    SyncFighterAuthorities(true, false);
    ForceNetUpdate();
    LogSparringEvent(TEXT("RoundStarted"), At);
    return true;
}

bool AU06SparringArena::ReturnToStaging(double At)
{
    if (!HasAuthority()) return false;
    auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>();
    if (W) W->DrainAt(At);

    for (AU01Character* F : { Snapshot.FighterA.Get(), Snapshot.FighterB.Get() })
    {
        if (!F) continue;
        if (W) W->RevokeAllForBuildSwitch(F->NetworkPawnId, At);
        if (F->Combat)
        {
            F->Combat->ResetEncounterCombat(At);
            F->Combat->ClearCombatTimerForStaging();
        }
        F->GetU01Movement()->ResetEncounterMotor();
    }
    if (Snapshot.FighterA)
    {
        Snapshot.FighterA->SetActorTransform(SpawnTransformA(), false, nullptr, ETeleportType::TeleportPhysics);
        if (W) W->RebaseResetSubject(Snapshot.FighterA);
    }
    if (Snapshot.FighterB)
    {
        Snapshot.FighterB->SetActorTransform(SpawnTransformB(), false, nullptr, ETeleportType::TeleportPhysics);
        if (W) W->RebaseResetSubject(Snapshot.FighterB);
    }

    Snapshot.State = uint8(EU06SparringState::Staging);
    Snapshot.WinnerPawnId.Invalidate();
    Snapshot.WinnerLabel.Reset();
    Snapshot.StatusNotice = TEXT("Khu An Toan: Co the doi Nghe/Bien Thuc/8 o [K] va chuyen PvE/PvP.");
    if (StagingSafeZone) StagingSafeZone->SetZoneActive(true);
    SyncFighterAuthorities(false, true);
    ForceNetUpdate();
    LogSparringEvent(TEXT("ReturnedToStaging"), At);
    return true;
}

void AU06SparringArena::ConfirmDefeat(AActor* Defeated, double At)
{
    if (!HasAuthority() || Snapshot.State != uint8(EU06SparringState::Active)) return;
    if (Defeated != Snapshot.FighterA && Defeated != Snapshot.FighterB) return;

    AU01Character* Winner = (Defeated == Snapshot.FighterA) ? Snapshot.FighterB.Get() : Snapshot.FighterA.Get();
    Snapshot.State = uint8(EU06SparringState::Finished);
    if (Winner)
    {
        Snapshot.WinnerPawnId = Winner->NetworkPawnId;
        const TCHAR* ProfStr = (Winner->Combat && Winner->Combat->GetU06Loadout().Profession == uint8(AnimeMMORPG::U06::EProfession::CoXa))
            ? TEXT("CoXa") : TEXT("KiemVu");
        const FString NameStr = Winner->GetPlayerState() ? Winner->GetPlayerState()->GetPlayerName() : Winner->GetName();
        Snapshot.WinnerLabel = FString::Printf(TEXT("%s (%s)"), *NameStr, ProfStr);
        Snapshot.StatusNotice = FString::Printf(TEXT("Hiep %u KET THUC - THANG: %s | Nhan [K] de ve Khu An Toan hoac dau lai."),
            Snapshot.RoundNumber, *Snapshot.WinnerLabel);
    }

    auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>();
    for (AU01Character* F : { Snapshot.FighterA.Get(), Snapshot.FighterB.Get() })
    {
        if (!F) continue;
        if (W) W->RevokeAllForBuildSwitch(F->NetworkPawnId, At);
        if (F->Combat)
        {
            if (W) W->ApplyLifecycle(F->Combat, At, AnimeMMORPG::U03::ECutoff::Return, false);
            F->Combat->SetInActiveMatchAuthority(false);
        }
    }
    ForceNetUpdate();
    LogSparringEvent(TEXT("RoundFinished"), At);
}

void AU06SparringArena::LogSparringEvent(const TCHAR* Event, double At) const
{
    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("event"), Event);
    J->SetNumberField(TEXT("at"), At);
    J->SetNumberField(TEXT("state"), Snapshot.State);
    J->SetNumberField(TEXT("ruleSet"), Snapshot.RuleSet);
    J->SetNumberField(TEXT("round"), Snapshot.RoundNumber);
    J->SetStringField(TEXT("winnerPawn"), Snapshot.WinnerPawnId.ToString());
    J->SetStringField(TEXT("winnerLabel"), Snapshot.WinnerLabel);
    if (Snapshot.FighterA)
    {
        J->SetStringField(TEXT("fighterAPawn"), Snapshot.FighterA->NetworkPawnId.ToString());
        J->SetNumberField(TEXT("fighterAHP"), Snapshot.FighterA->Vital ? Snapshot.FighterA->Vital->GetSnapshot().HP : -1);
        J->SetNumberField(TEXT("fighterAProf"), Snapshot.FighterA->Combat ? Snapshot.FighterA->Combat->GetU06Loadout().Profession : 0);
    }
    if (Snapshot.FighterB)
    {
        J->SetStringField(TEXT("fighterBPawn"), Snapshot.FighterB->NetworkPawnId.ToString());
        J->SetNumberField(TEXT("fighterBHP"), Snapshot.FighterB->Vital ? Snapshot.FighterB->Vital->GetSnapshot().HP : -1);
        J->SetNumberField(TEXT("fighterBProf"), Snapshot.FighterB->Combat ? Snapshot.FighterB->Combat->GetU06Loadout().Profession : 0);
    }
    FString Out;
    FJsonSerializer::Serialize(J, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out));
    UE_LOG(LogU06Sparring, Display, TEXT("U06_SPARRING_EVENT %s"), *Out);
}
