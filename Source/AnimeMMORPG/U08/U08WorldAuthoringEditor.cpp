#include "U08WorldAuthoringEditor.h"

#if WITH_EDITOR
#include "U08PvEGameMode.h"
#include "U08PvEMonster.h"
#include "U08WorldActors.h"
#include "U06/U06SparringArena.h"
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

DEFINE_LOG_CATEGORY_STATIC(LogU08Authoring, Log, All);

UU08BuildPvESliceCommandlet::UU08BuildPvESliceCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UU08BuildPvESliceCommandlet::Main(const FString& Params)
{
    const FString Result = BuildPvESliceMap();
    UE_LOG(LogU08Authoring, Display, TEXT("U08BuildPvESlice Result: %s"), *Result);
    return Result.StartsWith(TEXT("SUCCESS")) ? 0 : 1;
}

FString UU08BuildPvESliceCommandlet::BuildPvESliceMap()
{
#if WITH_EDITOR
    if (!IsRunningCommandlet())
        return TEXT("ERROR: U08 map authoring requires isolated commandlet (never author into running Editor)");

    const FString MapPath = TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice");
    UWorld* W = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!W)
        return TEXT("ERROR: failed to create blank map");

    FlushAsyncLoading();
    W->GetWorldSettings()->DefaultGameMode = AU08PvEGameMode::StaticClass();

    UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!CubeMesh)
        return TEXT("ERROR: failed to load /Engine/BasicShapes/Cube.Cube");

    auto SpawnBox = [&](const FString& Label, const FVector& Center, const FVector& HalfExtents) -> AStaticMeshActor*
    {
        FActorSpawnParameters P;
        P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator, P);
        if (!A) return nullptr;
        A->Tags.Add(TEXT("U08PvESliceAuthored"));
        A->SetActorLabel(Label);
        UStaticMeshComponent* C = A->GetStaticMeshComponent();
        C->SetStaticMesh(CubeMesh);
        // BasicShapes/Cube is 100x100x100 cm -> scale = HalfExtents * 0.02
        A->SetActorScale3D(HalfExtents * 0.02);
        C->SetCollisionProfileName(TEXT("BlockAll"));
        C->SetCanEverAffectNavigation(true);
        return A;
    };

    // 1. Basic blockout lighting so map is clearly readable in packaged Win64 smoke & playtest.
    {
        FActorSpawnParameters LP;
        LP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(FVector(0., 0., 1200.), FRotator(-50., 35., 0.), LP))
        {
            Sun->SetActorLabel(TEXT("U08_SunLight"));
            if (auto* LC = Sun->GetComponent())
            {
                LC->SetMobility(EComponentMobility::Movable);
                LC->SetIntensity(3.5f);
            }
        }
        if (ASkyLight* Sky = W->SpawnActor<ASkyLight>(FVector(0., 0., 1400.), FRotator::ZeroRotator, LP))
        {
            Sky->SetActorLabel(TEXT("U08_SkyLight"));
            if (auto* SC = Sky->GetLightComponent())
            {
                SC->SetMobility(EComponentMobility::Movable);
                SC->SetIntensity(1.0f);
                SC->bLowerHemisphereIsBlack = false;
            }
        }
    }

    // 2. Continuous floor: 126 m x 68 m (X in [-3200, 9400], Y in [-3400, 3400], top at Z = 0).
    SpawnBox(TEXT("U08_Floor_Main"), FVector(3100., 0., -50.), FVector(6300., 3400., 50.));

    // 3. Perimeter walls to prevent falling off map.
    SpawnBox(TEXT("U08_Wall_West"),  FVector(-3250., 0., 250.),   FVector(50., 3450., 250.));
    SpawnBox(TEXT("U08_Wall_East"),  FVector(9450., 0., 250.),    FVector(50., 3450., 250.));
    SpawnBox(TEXT("U08_Wall_North"), FVector(3100., -3450., 250.), FVector(6350., 50., 250.));
    SpawnBox(TEXT("U08_Wall_South"), FVector(3100., 3450., 250.),  FVector(6350., 50., 250.));

    // 4. Safe Hub partition wall at X = 0 (open 8m gate for Y in [-400, +400]).
    SpawnBox(TEXT("U08_HubWall_North"), FVector(0., -1900., 200.), FVector(50., 1500., 200.));
    SpawnBox(TEXT("U08_HubWall_South"), FVector(0., 1900., 200.),  FVector(50., 1500., 200.));

    // 5. Tactical cover obstacles across the 3 camps + Elite Arena (PVE_CONTENT_SPEC.md §1).
    SpawnBox(TEXT("U08_Cover_MeleePillarA"), FVector(2200., -1050., 140.), FVector(60., 60., 140.));
    SpawnBox(TEXT("U08_Cover_MeleePillarB"), FVector(2200., -550., 140.),  FVector(60., 60., 140.));
    SpawnBox(TEXT("U08_Cover_RangedWallA"),  FVector(3300., 1000., 120.),  FVector(30., 200., 120.));
    SpawnBox(TEXT("U08_Cover_RangedWallB"),  FVector(3950., 1350., 120.),  FVector(30., 200., 120.));
    SpawnBox(TEXT("U08_Cover_ElitePillarA"), FVector(7400., -550., 140.),  FVector(60., 60., 140.));
    SpawnBox(TEXT("U08_Cover_ElitePillarB"), FVector(7400., 550., 140.),   FVector(60., 60., 140.));

    // 6. Safe Zones (Hub + Field Outpost).
    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (AU06SafeZoneVolume* HubSafe = W->SpawnActor<AU06SafeZoneVolume>(FVector(-1500., 0., 120.), FRotator::ZeroRotator, SP))
    {
        HubSafe->SetActorLabel(TEXT("U08_SafeZone_Hub"));
        HubSafe->ConfigureZone(FVector(1500., 1400., 260.), TEXT("[ KHU AN TOAN - TRUNG TAM U08 | K / I ]"));
    }
    if (AU06SafeZoneVolume* OutpostSafe = W->SpawnActor<AU06SafeZoneVolume>(FVector(4500., 0., 120.), FRotator::ZeroRotator, SP))
    {
        OutpostSafe->SetActorLabel(TEXT("U08_SafeZone_Outpost"));
        OutpostSafe->ConfigureZone(FVector(400., 400., 240.), TEXT("[ KHU AN TOAN - TIEN DON CHECKPOINT ]"));
    }

    // 7. PlayerStart, 2 Checkpoints, and 1 Storage Chest.
    if (APlayerStart* Start = W->SpawnActor<APlayerStart>(FVector(-1800., 0., 98.15), FRotator::ZeroRotator, SP))
    {
        Start->SetActorLabel(TEXT("U08_PlayerStart_Hub"));
    }
    if (AU08CheckpointActor* HubCp = W->SpawnActor<AU08CheckpointActor>(FVector(-1800., 0., 0.), FRotator::ZeroRotator, SP))
    {
        HubCp->SetActorLabel(TEXT("U08_Checkpoint_HubGate"));
        HubCp->ConfigureCheckpoint(TEXT("U08_HUB_GATE"), TEXT("Cong Trung Tam An Toan"), true);
    }
    if (AU08CheckpointActor* OutpostCp = W->SpawnActor<AU08CheckpointActor>(FVector(4500., 0., 0.), FRotator::ZeroRotator, SP))
    {
        OutpostCp->SetActorLabel(TEXT("U08_Checkpoint_FieldOutpost"));
        OutpostCp->ConfigureCheckpoint(TEXT("U08_FIELD_OUTPOST"), TEXT("Tien Don Canh Gac"), false);
    }
    if (AU08StorageActor* Chest = W->SpawnActor<AU08StorageActor>(FVector(-1200., 400., 0.), FRotator(0., -90., 0.), SP))
    {
        Chest->SetActorLabel(TEXT("U08_Storage_HubChest"));
    }

    // 8. Eight PvE Monsters across 4 archetypes (3 Melee, 2 Ranged, 2 Mobile, 1 Elite).
    struct FMobPlacement { const TCHAR* SpawnId; const TCHAR* Archetype; FVector Loc; float Yaw; };
    const FMobPlacement Placements[] = {
        { TEXT("MOB_MELEE_01"),  TEXT("U08_MELEE"),  FVector(1900., -800.,  98.15), 180.f },
        { TEXT("MOB_MELEE_02"),  TEXT("U08_MELEE"),  FVector(2400., -1200., 98.15), 180.f },
        { TEXT("MOB_MELEE_03"),  TEXT("U08_MELEE"),  FVector(2600., -400.,  98.15), 180.f },
        { TEXT("MOB_RANGED_01"), TEXT("U08_RANGED"), FVector(3600., 1100.,  98.15), 180.f },
        { TEXT("MOB_RANGED_02"), TEXT("U08_RANGED"), FVector(4300., 1400.,  98.15), 180.f },
        { TEXT("MOB_MOBILE_01"), TEXT("U08_MOBILE"), FVector(5100., -900.,  98.15), 180.f },
        { TEXT("MOB_MOBILE_02"), TEXT("U08_MOBILE"), FVector(5800., -1300., 98.15), 180.f },
        { TEXT("MOB_ELITE_01"),  TEXT("U08_ELITE"),  FVector(8100., 0.,     98.15), 180.f },
    };
    int32 MobIdx = 0;
    for (const auto& M : Placements)
    {
        ++MobIdx;
        const FTransform X(FRotator(0., M.Yaw, 0.), M.Loc);
        AU08PvEMonster* Mob = W->SpawnActorDeferred<AU08PvEMonster>(AU08PvEMonster::StaticClass(), X, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Mob) return TEXT("ERROR: failed to spawn monster ") + FString(M.SpawnId);
        Mob->ArchetypeId = M.Archetype;
        Mob->MobSpawnId = M.SpawnId;
        Mob->NetworkPawnId = FGuid(8080, 1, 1, MobIdx);
        Mob->FinishSpawning(X);
        Mob->SetActorLabel(M.SpawnId);
    }

    // 9. RecastNavMesh bounds volume covering the entire 126m x 68m playspace.
    UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(W);
    if (!Nav)
    {
        FNavigationSystem::AddNavigationSystemToWorld(*W, FNavigationSystemRunMode::EditorMode);
        Nav = UNavigationSystemV1::GetCurrent(W);
    }
    if (!Nav) return TEXT("ERROR: failed to initialize NavigationSystemV1");

    ANavMeshBoundsVolume* NavVol = W->SpawnActor<ANavMeshBoundsVolume>(FVector(3100., 0., 300.), FRotator::ZeroRotator, SP);
    if (!NavVol) return TEXT("ERROR: failed to spawn NavMeshBoundsVolume");
    NavVol->SetActorLabel(TEXT("U08_NavMeshBounds"));
    NavVol->Tags.Add(TEXT("U08PvESliceAuthored"));
    UCubeBuilder* Builder = NewObject<UCubeBuilder>(NavVol);
    Builder->X = 12800.f;
    Builder->Y = 7000.f;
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

    // 10. Synchronous pathfinding self-checks: Hub -> Outpost -> Elite Arena.
    auto CheckPath = [&](const FVector& A, const FVector& B, const TCHAR* Name) -> bool
    {
        UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(W, A, B);
        return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2;
    };
    if (!CheckPath(FVector(-1800., 0., 50.), FVector(4500., 0., 50.), TEXT("HubToOutpost")))
        return TEXT("ERROR: incomplete NavMesh path Hub -> Outpost");
    if (!CheckPath(FVector(4500., 0., 50.), FVector(7900., 0., 50.), TEXT("OutpostToElite")))
        return TEXT("ERROR: incomplete NavMesh path Outpost -> Elite");

    if (!UEditorLoadingAndSavingUtils::SaveMap(W, MapPath))
        return TEXT("ERROR: failed to save ") + MapPath;

    return TEXT("SUCCESS: Authored /Game/AnimeMMORPG/Maps/L_U08_PvESlice with 2 SafeZones, 2 Checkpoints, 1 Storage, 8 PvE Monsters (4 archetypes), cover geometry, and verified RecastNavMesh");
#else
    return TEXT("ERROR: editor only");
#endif
}
