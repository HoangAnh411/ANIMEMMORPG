#include "U09DungeonActors.h"
#include "U09DungeonWorldSubsystem.h"
#include "U09PvPMatchSubsystem.h"
#include "U02/U02HurtboxComponent.h"
#include "U02/U02VitalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AU09DungeonGateActor::AU09DungeonGateActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = false;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("GateRoot"));

    GateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateMesh"));
    GateMesh->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) GateMesh->SetStaticMesh(Cube.Object);
    GateMesh->SetCanEverAffectNavigation(false);
    GateMesh->SetRelativeLocation(FVector(0., 0., 220.));

    LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("GateLabel"));
    LabelText->SetupAttachment(RootComponent);
    LabelText->SetRelativeLocation(FVector(0., 0., 460.));
    LabelText->SetHorizontalAlignment(EHTA_Center);
    LabelText->SetWorldSize(24.f);
    LabelText->SetTextRenderColor(FColor(255, 190, 95));
}

void AU09DungeonGateActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU09DungeonGateActor, GateId);
    DOREPLIFETIME(AU09DungeonGateActor, DisplayLabel);
    DOREPLIFETIME(AU09DungeonGateActor, GateHalfExtents);
    DOREPLIFETIME(AU09DungeonGateActor, bIsOpen);
}

void AU09DungeonGateActor::BeginPlay()
{
    Super::BeginPlay();
    ApplyGateState();
    if (HasAuthority() && GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
        {
            Dungeon->RegisterGate(this);
        }
        if (auto* PvP = GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())
        {
            PvP->RegisterGate(this);
        }
    }
}

void AU09DungeonGateActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority() && GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
        {
            Dungeon->UnregisterGate(this);
        }
        if (auto* PvP = GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())
        {
            PvP->UnregisterGate(this);
        }
    }
    Super::EndPlay(Reason);
}

void AU09DungeonGateActor::ConfigureGate(const FString& InGateId, const FVector& InHalfExtents, const FString& InLabel, bool bInitiallyOpen)
{
    GateId = InGateId;
    GateHalfExtents = InHalfExtents;
    DisplayLabel = InLabel;
    bIsOpen = bInitiallyOpen;
    ApplyGateState();
    ForceNetUpdate();
}

void AU09DungeonGateActor::SetGateOpenAuthority(bool bOpen)
{
    if (!HasAuthority()) return;
    bIsOpen = bOpen;
    ApplyGateState();
    ForceNetUpdate();
}

void AU09DungeonGateActor::OnRep_GateState()
{
    ApplyGateState();
}

void AU09DungeonGateActor::ApplyGateState()
{
    if (GateMesh)
    {
        GateMesh->SetRelativeLocation(FVector(0., 0., GateHalfExtents.Z));
        GateMesh->SetRelativeScale3D(GateHalfExtents * 0.02);
        GateMesh->SetCanEverAffectNavigation(false);
        if (bIsOpen)
        {
            GateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            GateMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
            GateMesh->SetVisibility(false);
        }
        else
        {
            GateMesh->SetCollisionProfileName(TEXT("BlockAll"));
            GateMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            GateMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
            GateMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
            GateMesh->SetVisibility(true);
        }
    }
    if (LabelText)
    {
        LabelText->SetRelativeLocation(FVector(0., 0., GateHalfExtents.Z * 2.0 + 35.));
        LabelText->SetText(FText::FromString(FString::Printf(
            TEXT("[%s | %s]"),
            *DisplayLabel,
            bIsOpen ? TEXT("DA MO") : TEXT("DA KHOA"))));
        LabelText->SetTextRenderColor(bIsOpen ? FColor(120, 245, 165) : FColor(255, 145, 95));
    }
}

// =========================================================================

AU09DungeonCoreActor::AU09DungeonCoreActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("CoreRoot"));

    Hurtbox = CreateDefaultSubobject<UU02HurtboxComponent>(TEXT("CoreHurtbox"));
    Hurtbox->SetupAttachment(RootComponent);
    Hurtbox->StableHurtboxId = 1;
    Hurtbox->SetSphereRadius(80.f);

    Vital = CreateDefaultSubobject<UU02VitalComponent>(TEXT("CoreVital"));

    CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
    CoreMesh->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) CoreMesh->SetStaticMesh(Cube.Object);
    CoreMesh->SetRelativeScale3D(FVector(0.85, 0.85, 1.35));
    CoreMesh->SetRelativeRotation(FRotator(0., 45., 0.));
    CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CoreMesh->SetCanEverAffectNavigation(false);

    LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CoreLabel"));
    LabelText->SetupAttachment(RootComponent);
    LabelText->SetRelativeLocation(FVector(0., 0., 135.));
    LabelText->SetHorizontalAlignment(EHTA_Center);
    LabelText->SetWorldSize(22.f);
    LabelText->SetTextRenderColor(FColor(255, 120, 90));
}

void AU09DungeonCoreActor::PostInitializeComponents()
{
    if (!NetworkPawnId.IsValid())
    {
        NetworkPawnId = FGuid::NewGuid();
    }
    if (Hurtbox)
    {
        Hurtbox->SetFixtureSubject({ NetworkPawnId, LifeGeneration });
    }
    Super::PostInitializeComponents();
}

void AU09DungeonCoreActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU09DungeonCoreActor, NetworkPawnId);
    DOREPLIFETIME(AU09DungeonCoreActor, LifeGeneration);
    DOREPLIFETIME(AU09DungeonCoreActor, DetonateAtServerSeconds);
    DOREPLIFETIME(AU09DungeonCoreActor, bDetonated);
}

void AU09DungeonCoreActor::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority() && GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
        {
            Dungeon->RegisterResonanceCore(this);
        }
    }
    RefreshVisuals();
}

void AU09DungeonCoreActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority() && GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
        {
            Dungeon->UnregisterResonanceCore(this);
        }
    }
    Super::EndPlay(Reason);
}

void AU09DungeonCoreActor::InitializeCoreAuthority(int32 InMaxHP, double InDetonateAtServerSeconds)
{
    if (!HasAuthority()) return;
    if (!NetworkPawnId.IsValid()) NetworkPawnId = FGuid::NewGuid();
    DetonateAtServerSeconds = InDetonateAtServerSeconds;
    if (Hurtbox) Hurtbox->SetFixtureSubject({ NetworkPawnId, LifeGeneration });
    if (Vital) Vital->ConfigureAuthorityStats(FMath::Max(1, InMaxHP), 1.0, 0.0, 0.0, false);
    RefreshVisuals();
    ForceNetUpdate();
}

void AU09DungeonCoreActor::Tick(float Dt)
{
    Super::Tick(Dt);
    if (GetNetMode() != NM_DedicatedServer)
    {
        RefreshVisuals();
    }
}

void AU09DungeonCoreActor::RefreshVisuals()
{
    if (!Vital) return;
    const auto V = Vital->GetSnapshot();
    const bool bAlive = !V.bDead && !bDetonated;
    if (CoreMesh)
    {
        CoreMesh->SetVisibility(bAlive);
    }
    if (LabelText)
    {
        LabelText->SetVisibility(bAlive);
        if (bAlive && GetWorld())
        {
            const auto* Clock = GetWorld()->GetGameState();
            const double Now = Clock ? Clock->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
            const double Rem = FMath::Max(0., DetonateAtServerSeconds - Now);
            LabelText->SetText(FText::FromString(FString::Printf(
                TEXT("[LOI CONG HUONG] %d/%d | %.1fs"), V.HP, V.MaxHP, Rem)));
        }
    }
}

// =========================================================================

AU09DungeonStateActor::AU09DungeonStateActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = false;
}

void AU09DungeonStateActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU09DungeonStateActor, InstanceId);
    DOREPLIFETIME(AU09DungeonStateActor, Mode);
    DOREPLIFETIME(AU09DungeonStateActor, Stage);
    DOREPLIFETIME(AU09DungeonStateActor, bBossEncounterActive);
    DOREPLIFETIME(AU09DungeonStateActor, CurrentAnchorId);
    DOREPLIFETIME(AU09DungeonStateActor, CurrentAnchorDisplayName);
    DOREPLIFETIME(AU09DungeonStateActor, StatusBannerText);
    DOREPLIFETIME(AU09DungeonStateActor, WipeCount);
    DOREPLIFETIME(AU09DungeonStateActor, RevivesCount);
    DOREPLIFETIME(AU09DungeonStateActor, StartServerSeconds);
    DOREPLIFETIME(AU09DungeonStateActor, WipeResetAtSeconds);
    DOREPLIFETIME(AU09DungeonStateActor, SoloRespawnAtSeconds);
    DOREPLIFETIME(AU09DungeonStateActor, ReviveRescuerCharacterId);
    DOREPLIFETIME(AU09DungeonStateActor, ReviveTargetName);
    DOREPLIFETIME(AU09DungeonStateActor, ReviveEndServerSeconds);
    DOREPLIFETIME(AU09DungeonStateActor, ReviveDurationSeconds);
    DOREPLIFETIME(AU09DungeonStateActor, Members);
    DOREPLIFETIME(AU09DungeonStateActor, MemberRewards);
    DOREPLIFETIME(AU09DungeonStateActor, SharedResult);
}

const FU09DungeonResultSummary* AU09DungeonStateActor::FindRewardForCharacter(const FString& CharacterId) const
{
    if (!CharacterId.IsEmpty())
    {
        for (const auto& Entry : MemberRewards)
        {
            if (Entry.CharacterId == CharacterId)
                return &Entry.Summary;
        }
    }
    return SharedResult.bCleared ? &SharedResult : nullptr;
}
