#include "U08WorldActors.h"
#include "U08PvEWorldSubsystem.h"
#include "U08PvETypes.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AU08CheckpointActor::AU08CheckpointActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = false;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("CheckpointRoot"));

    PillarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CheckpointPillar"));
    PillarMesh->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (Cyl.Succeeded()) PillarMesh->SetStaticMesh(Cyl.Object);
    PillarMesh->SetRelativeLocation(FVector(0., 0., 110.));
    PillarMesh->SetRelativeScale3D(FVector(0.55, 0.55, 2.2));
    PillarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PillarMesh->SetCanEverAffectNavigation(false);

    LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CheckpointLabel"));
    LabelText->SetupAttachment(RootComponent);
    LabelText->SetRelativeLocation(FVector(0., 0., 250.));
    LabelText->SetHorizontalAlignment(EHTA_Center);
    LabelText->SetWorldSize(22.f);
    LabelText->SetTextRenderColor(FColor(120, 235, 255));
}

void AU08CheckpointActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU08CheckpointActor, AnchorId);
    DOREPLIFETIME(AU08CheckpointActor, DisplayName);
    DOREPLIFETIME(AU08CheckpointActor, bIsDefaultHub);
}

void AU08CheckpointActor::BeginPlay()
{
    Super::BeginPlay();
    RefreshVisuals();
    if (HasAuthority() && GetWorld())
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->RegisterCheckpoint(this);
    }
}

void AU08CheckpointActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority() && GetWorld())
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->UnregisterCheckpoint(this);
    }
    Super::EndPlay(Reason);
}

void AU08CheckpointActor::ConfigureCheckpoint(const FString& InAnchorId, const FString& InDisplayName, bool bInDefaultHub)
{
    AnchorId = InAnchorId;
    DisplayName = InDisplayName;
    bIsDefaultHub = bInDefaultHub;
    RefreshVisuals();
    ForceNetUpdate();
}

void AU08CheckpointActor::RefreshVisuals()
{
    if (LabelText)
    {
        LabelText->SetText(FText::FromString(FString::Printf(TEXT("[CHECKPOINT | G]\n%s"), *DisplayName)));
    }
}

FTransform AU08CheckpointActor::GetRespawnTransform() const
{
    // Spawn slightly offset in front of pillar at standing capsule center Z = 98.15 cm.
    const FVector Loc = GetActorLocation();
    return FTransform(GetActorRotation(), FVector(Loc.X + 120., Loc.Y, FMath::Max(Loc.Z, 98.15)));
}

// =========================================================================

AU08StorageActor::AU08StorageActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = false;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("StorageRoot"));

    ChestMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChestMesh"));
    ChestMesh->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) ChestMesh->SetStaticMesh(Cube.Object);
    ChestMesh->SetRelativeLocation(FVector(0., 0., 55.));
    ChestMesh->SetRelativeScale3D(FVector(1.1, 0.75, 0.85));
    ChestMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChestMesh->SetCanEverAffectNavigation(false);

    LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StorageLabel"));
    LabelText->SetupAttachment(RootComponent);
    LabelText->SetRelativeLocation(FVector(0., 0., 165.));
    LabelText->SetHorizontalAlignment(EHTA_Center);
    LabelText->SetWorldSize(20.f);
    LabelText->SetTextRenderColor(FColor(255, 225, 130));
    LabelText->SetText(FText::FromString(TEXT("[RUONG KHO | G]\nKho 160 o & Kho Thuong")));
}

void AU08StorageActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU08StorageActor, DisplayName);
}

void AU08StorageActor::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority() && GetWorld())
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->RegisterStorage(this);
    }
}

void AU08StorageActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority() && GetWorld())
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->UnregisterStorage(this);
    }
    Super::EndPlay(Reason);
}

// =========================================================================

AU08LootDropActor::AU08LootDropActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("LootRoot"));

    DropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DropMesh"));
    DropMesh->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) DropMesh->SetStaticMesh(Cube.Object);
    DropMesh->SetRelativeLocation(FVector(0., 0., 28.));
    DropMesh->SetRelativeScale3D(FVector(0.45, 0.45, 0.45));
    DropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DropMesh->SetCanEverAffectNavigation(false);

    LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DropLabel"));
    LabelText->SetupAttachment(RootComponent);
    LabelText->SetRelativeLocation(FVector(0., 0., 95.));
    LabelText->SetHorizontalAlignment(EHTA_Center);
    LabelText->SetWorldSize(18.f);
    LabelText->SetTextRenderColor(FColor(255, 240, 120));
}

void AU08LootDropActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU08LootDropActor, DropId);
    DOREPLIFETIME(AU08LootDropActor, MobSpawnId);
    DOREPLIFETIME(AU08LootDropActor, DeathGeneration);
    DOREPLIFETIME(AU08LootDropActor, OwnerCharacterId);
    DOREPLIFETIME(AU08LootDropActor, GoldAmount);
    DOREPLIFETIME(AU08LootDropActor, Items);
    DOREPLIFETIME(AU08LootDropActor, bClaimed);
}

void AU08LootDropActor::BeginPlay()
{
    Super::BeginPlay();
    RefreshVisuals();
    if (HasAuthority() && GetWorld())
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->RegisterLootDrop(this);
    }
}

void AU08LootDropActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority() && GetWorld())
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            PvE->UnregisterLootDrop(this);
    }
    Super::EndPlay(Reason);
}

void AU08LootDropActor::InitializeDropAuthority(
    const FString& InMobSpawnId,
    uint32 InDeathGeneration,
    const FString& InOwnerCharacterId,
    int64 InGoldAmount,
    const TArray<FU08DropItemEntry>& InItems,
    double InDespawnAtSeconds)
{
    MobSpawnId = InMobSpawnId;
    DeathGeneration = InDeathGeneration;
    OwnerCharacterId = InOwnerCharacterId;
    GoldAmount = InGoldAmount;
    Items = InItems;
    DespawnAtSeconds = InDespawnAtSeconds;
    DropId = FString::Printf(TEXT("drop:%s:%u:%s"), *MobSpawnId, DeathGeneration, OwnerCharacterId.IsEmpty() ? TEXT("solo") : *OwnerCharacterId);
    RefreshVisuals();
    ForceNetUpdate();
}

void AU08LootDropActor::Tick(float Dt)
{
    Super::Tick(Dt);
    if (HasAuthority() && DespawnAtSeconds > 0. && GetWorld() && GetWorld()->GetTimeSeconds() >= DespawnAtSeconds && !bClaimInFlight)
    {
        Destroy();
        return;
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        RefreshVisuals();
    }
}

FString AU08LootDropActor::BuildPromptText() const
{
    TArray<FString> Parts;
    if (GoldAmount > 0)
        Parts.Add(FString::Printf(TEXT("%lld Vang"), GoldAmount));
    for (const auto& Entry : Items)
    {
        const auto* Def = AnimeMMORPG::U08::FU08PvECatalog::Get().FindItem(Entry.ItemDefId);
        const FString Name = Def ? Def->DisplayName : Entry.ItemDefId;
        Parts.Add(FString::Printf(TEXT("%s x%d"), *Name, Entry.Quantity));
    }
    return FString::Printf(TEXT("[LOOT | G] %s"), *FString::Join(Parts, TEXT(", ")));
}

FString AU08LootDropActor::BuildDeterministicIdempotencyKey(const FString& CharacterId) const
{
    return FString::Printf(TEXT("drop:%s:%u:char:%s"),
        *MobSpawnId, DeathGeneration, CharacterId.IsEmpty() ? TEXT("local") : *CharacterId);
}

void AU08LootDropActor::RefreshVisuals()
{
    if (LabelText)
    {
        LabelText->SetText(FText::FromString(BuildPromptText()));
    }
}
