#include "U09WorldAuthoringEditor.h"

#if WITH_EDITOR
#include "U09DungeonActors.h"
#include "U09DungeonBoss.h"
#include "U09DungeonGameMode.h"
#include "U06/U06SparringArena.h"
#include "U08/U08WorldActors.h"
#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogU09Authoring, Log, All);

UU09BuildDungeonSliceCommandlet::UU09BuildDungeonSliceCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UU09BuildDungeonSliceCommandlet::Main(const FString& Params)
{
    const FString Result = BuildDungeonSliceMap();
    UE_LOG(LogU09Authoring, Display, TEXT("U09BuildDungeonSlice Result: %s"), *Result);
    return Result.StartsWith(TEXT("SUCCESS")) ? 0 : 1;
}

FString UU09BuildDungeonSliceCommandlet::BuildDungeonSliceMap()
{
#if WITH_EDITOR
    if (!IsRunningCommandlet())
        return TEXT("ERROR: U09 map authoring requires isolated commandlet (never author into running Editor)");

    const FString MapPath = TEXT("/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice");
    UWorld* W = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!W)
        return TEXT("ERROR: failed to create blank map");

    FlushAsyncLoading();
    W->GetWorldSettings()->DefaultGameMode = AU09DungeonGameMode::StaticClass();

    UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!CubeMesh)
        return TEXT("ERROR: failed to load /Engine/BasicShapes/Cube.Cube");

    auto SpawnBox = [&](const FString& Label, const FVector& Center, const FVector& HalfExtents) -> AStaticMeshActor*
    {
        FActorSpawnParameters P;
        P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator, P);
        if (!A) return nullptr;
        A->Tags.Add(TEXT("U09DungeonSliceAuthored"));
        A->SetActorLabel(Label);
        UStaticMeshComponent* C = A->GetStaticMeshComponent();
        C->SetStaticMesh(CubeMesh);
        A->SetActorScale3D(HalfExtents * 0.02);
        C->SetCollisionProfileName(TEXT("BlockAll"));
        C->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
        C->SetCanEverAffectNavigation(true);
        return A;
    };

    // 1. Directional & Skylight for clear playtest/smoke visibility
    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(FVector(900., 0., 1200.), FRotator(-50., 35., 0.), SP))
    {
        Sun->SetActorLabel(TEXT("U09_SunLight"));
        if (auto* LC = Sun->GetComponent())
        {
            LC->SetMobility(EComponentMobility::Movable);
            LC->SetIntensity(3.5f);
        }
    }
    if (ASkyLight* Sky = W->SpawnActor<ASkyLight>(FVector(900., 0., 1400.), FRotator::ZeroRotator, SP))
    {
        Sky->SetActorLabel(TEXT("U09_SkyLight"));
        if (auto* SC = Sky->GetLightComponent())
        {
            SC->SetMobility(EComponentMobility::Movable);
            SC->SetIntensity(1.0f);
            SC->bLowerHemisphereIsBlack = false;
        }
    }

    // 2. Continuous floor: 106 m x 36 m (X in [-4400, 6200], Y in [-1800, 1800], top at Z = 0).
    SpawnBox(TEXT("U09_Floor_Main"), FVector(900., 0., -50.), FVector(5300., 1800., 50.));

    // 3. Outer perimeter walls
    SpawnBox(TEXT("U09_Wall_West"),  FVector(-4450., 0., 250.),     FVector(50., 1850., 250.));
    SpawnBox(TEXT("U09_Wall_East"),  FVector(6250., 0., 250.),      FVector(50., 1850., 250.));
    SpawnBox(TEXT("U09_Wall_North"), FVector(900., -1850., 250.),   FVector(5350., 50., 250.));
    SpawnBox(TEXT("U09_Wall_South"), FVector(900., +1850., 250.),   FVector(5350., 50., 250.));

    // 4. Three partition walls with 8m doorways (Y in [-400, +400]) + 3 AU09DungeonGateActors
    auto AddPartitionAndGate = [&](double WallX, const TCHAR* WallPrefix, const TCHAR* GateId, const TCHAR* GateLabel)
    {
        SpawnBox(FString::Printf(TEXT("%s_North"), WallPrefix), FVector(WallX, -1100., 220.), FVector(50., 700., 220.));
        SpawnBox(FString::Printf(TEXT("%s_South"), WallPrefix), FVector(WallX, +1100., 220.), FVector(50., 700., 220.));
        if (AU09DungeonGateActor* Gate = W->SpawnActor<AU09DungeonGateActor>(FVector(WallX, 0., 0.), FRotator::ZeroRotator, SP))
        {
            Gate->SetActorLabel(GateId);
            Gate->ConfigureGate(GateId, FVector(40., 400., 220.), GateLabel, false);
        }
    };
    AddPartitionAndGate(-2800., TEXT("U09_PartWall1"), TEXT("GATE_1"), TEXT("Cong Phong 1"));
    AddPartitionAndGate(-400.,  TEXT("U09_PartWall2"), TEXT("GATE_2"), TEXT("Cong Phong 2"));
    AddPartitionAndGate(+2000., TEXT("U09_PartWall3"), TEXT("GATE_3"), TEXT("Cong Phong Boss"));

    // 5. LOS cover pillars (DUNGEON_PVP_SPEC.md §1)
    SpawnBox(TEXT("U09_Cover_R1_North"),   FVector(-1600., -450., 140.), FVector(70., 70., 140.));
    SpawnBox(TEXT("U09_Cover_R1_South"),   FVector(-1600., +450., 140.), FVector(70., 70., 140.));
    SpawnBox(TEXT("U09_Cover_Boss_NW"),    FVector(2900., -700., 140.),  FVector(70., 70., 140.));
    SpawnBox(TEXT("U09_Cover_Boss_SW"),    FVector(2900., +700., 140.),  FVector(70., 70., 140.));
    SpawnBox(TEXT("U09_Cover_Boss_NE"),    FVector(4500., -700., 140.),  FVector(70., 70., 140.));
    SpawnBox(TEXT("U09_Cover_Boss_SE"),    FVector(4500., +700., 140.),  FVector(70., 70., 140.));

    // 6. Staging Safe Zone + PlayerStart + Checkpoints (U09_DUNGEON_START, U09_DUNGEON_MID)
    if (AU06SafeZoneVolume* StagingSafe = W->SpawnActor<AU06SafeZoneVolume>(FVector(-3500., 0., 120.), FRotator::ZeroRotator, SP))
    {
        StagingSafe->SetActorLabel(TEXT("U09_SafeZone_Staging"));
        StagingSafe->ConfigureZone(FVector(680., 900., 260.), TEXT("[ SANH CHUAN BI HAM NGUC | K / I ]"));
    }
    if (APlayerStart* Start = W->SpawnActor<APlayerStart>(FVector(-3600., 0., 98.15), FRotator::ZeroRotator, SP))
    {
        Start->SetActorLabel(TEXT("U09_PlayerStart_Staging"));
    }
    if (AU08CheckpointActor* StartCp = W->SpawnActor<AU08CheckpointActor>(FVector(-3600., 0., 0.), FRotator::ZeroRotator, SP))
    {
        StartCp->SetActorLabel(TEXT("U09_Checkpoint_Start"));
        StartCp->ConfigureCheckpoint(TEXT("U09_DUNGEON_START"), TEXT("Sanh Chuan Bi Ham Nguc"), true);
    }
    if (AU08CheckpointActor* MidCp = W->SpawnActor<AU08CheckpointActor>(FVector(1700., 0., 0.), FRotator::ZeroRotator, SP))
    {
        MidCp->SetActorLabel(TEXT("U09_Checkpoint_Mid"));
        MidCp->ConfigureCheckpoint(TEXT("U09_DUNGEON_MID"), TEXT("Tien Sanh Truoc Phong Boss"), false);
    }

    // 7. RecastNavMesh bounds volume covering the full 106m x 36m Dungeon corridor
    UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(W);
    if (!Nav)
    {
        FNavigationSystem::AddNavigationSystemToWorld(*W, FNavigationSystemRunMode::EditorMode);
        Nav = UNavigationSystemV1::GetCurrent(W);
    }
    if (!Nav) return TEXT("ERROR: failed to initialize NavigationSystemV1");

    ANavMeshBoundsVolume* NavVol = W->SpawnActor<ANavMeshBoundsVolume>(FVector(900., 0., 300.), FRotator::ZeroRotator, SP);
    if (!NavVol) return TEXT("ERROR: failed to spawn NavMeshBoundsVolume");
    NavVol->SetActorLabel(TEXT("U09_NavMeshBounds"));
    NavVol->Tags.Add(TEXT("U09DungeonSliceAuthored"));
    UCubeBuilder* Builder = NewObject<UCubeBuilder>(NavVol);
    Builder->X = 10800.f;
    Builder->Y = 3800.f;
    Builder->Z = 1000.f;
    UActorFactory::CreateBrushForVolumeActor(NavVol, Builder);
    if (!NavVol->Brush || !NavVol->GetComponentsBoundingBox(true).IsValid)
        return TEXT("ERROR: invalid NavMeshBoundsVolume brush");

    Nav->OnNavigationBoundsUpdated(NavVol);
    Nav->RemoveNavigationBuildLock(ENavigationBuildLock::NoUpdateInEditor | ENavigationBuildLock::InitialLock | ENavigationBuildLock::AsyncLoadLock);
    Nav->Tick(0.f);
    Nav->Build();

    int32 NavDataCount = 0;
    for (TActorIterator<ANavigationData> Data(W); Data; ++Data)
    {
        Data->EnsureBuildCompletion();
        ++NavDataCount;
    }
    if (NavDataCount == 0)
        return TEXT("ERROR: no generated RecastNavMesh data");

    // 8. Verify continuous NavMesh path Start -> Mid -> Boss
    auto CheckPath = [&](const FVector& A, const FVector& B) -> bool
    {
        UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(W, A, B);
        return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2;
    };
    if (!CheckPath(FVector(-3600., 0., 50.), FVector(1700., 0., 50.)))
        return TEXT("ERROR: incomplete NavMesh path Start -> Mid");
    if (!CheckPath(FVector(1700., 0., 50.), FVector(4000., 0., 50.)))
        return TEXT("ERROR: incomplete NavMesh path Mid -> Boss");

    if (!UEditorLoadingAndSavingUtils::SaveMap(W, MapPath))
        return TEXT("ERROR: failed to save ") + MapPath;

    return TEXT("SUCCESS: Authored /Game/AnimeMMORPG/Maps/L_U09_DungeonSlice with 3 gates, SafeZone, 2 Checkpoints, 6 cover pillars, and verified RecastNavMesh");
#else
    return TEXT("ERROR: editor only");
#endif
}
