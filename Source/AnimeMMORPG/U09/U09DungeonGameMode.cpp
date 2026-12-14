#include "U09DungeonGameMode.h"
#include "U09DungeonWorldSubsystem.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U07/U07BackendSubsystem.h"
#include "U08/U08PlayerProgressComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AU09DungeonGameMode::AU09DungeonGameMode()
{
    // Inherits DefaultPawnClass (BP_U01Character), PlayerControllerClass (BP_U01Controller), HUDClass (AU03EncounterHUD).
}

void AU09DungeonGameMode::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority()) return;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
        {
            if (U07->IsServerPersistenceEnabled())
            {
                FString ServerAddr;
                FString ServerRole = TEXT("dungeon");
                FParse::Value(FCommandLine::Get(), TEXT("U09ServerAddress="), ServerAddr);
                FParse::Value(FCommandLine::Get(), TEXT("U09ServerRole="), ServerRole);
                if (!ServerAddr.IsEmpty())
                {
                    TArray<FString> ActiveIds;
                    U07->RegisterServerInstance(ServerAddr, ServerRole, 16, ActiveIds, nullptr);
                }
            }
        }
    }
}

void AU09DungeonGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    AGameModeBase::PreLogin(Options, Address, UniqueId, ErrorMessage);
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
        {
            if (U07->IsServerPersistenceEnabled())
                U07->HandleServerPreLogin(Options, ErrorMessage);
        }
    }
}

void AU09DungeonGameMode::RestartPlayer(AController* Controller)
{
    FString ParsedInstanceId = UGameplayStatics::ParseOption(OptionsString, TEXT("InstanceId"));
    FString ParsedMode = UGameplayStatics::ParseOption(OptionsString, TEXT("Mode"));

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
        {
            if (U07->IsServerPersistenceEnabled())
            {
                if (U07->IsControllerPendingHydration(Controller))
                    return; // Defer spawn until Backend claim-character completes.
                if (const auto* Sess = U07->FindServerSession(Controller))
                {
                    if (!Sess->Ticket.InstanceId.IsEmpty()) ParsedInstanceId = Sess->Ticket.InstanceId;
                    if (!Sess->Ticket.InstanceMode.IsEmpty()) ParsedMode = Sess->Ticket.InstanceMode;
                }
            }
        }
    }

    auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>();
    if (Dungeon && !ParsedInstanceId.IsEmpty())
    {
        const EU09DungeonMode ModeEnum = ParsedMode.Equals(TEXT("story_solo"), ESearchCase::IgnoreCase)
            ? EU09DungeonMode::StorySolo
            : EU09DungeonMode::Group4;
        Dungeon->ConfigureDungeonAuthority(ParsedInstanceId, ModeEnum);
    }

    AGameModeBase::RestartPlayer(Controller);
    auto* PC = Cast<AU01PlayerController>(Controller);
    auto* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    if (!Pawn) return;

    FTransform SpawnX(FRotator::ZeroRotator, FVector(-3600.0, 0.0, 98.15));
    if (Dungeon)
    {
        FString CpName;
        Dungeon->FindCheckpointTransform(Dungeon->GetCurrentAnchorId(), SpawnX, CpName);
        if (GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
        {
            const int32 PlayerIdx = GetNumPlayers();
            const double YOff = ((PlayerIdx % 4) - 1.5) * 90.0;
            SpawnX.AddToTranslation(FVector(0.0, YOff, 0.0));
        }
    }

    Pawn->SetActorTransform(SpawnX, false, nullptr, ETeleportType::TeleportPhysics);
    if (PC) PC->SetControlRotation(SpawnX.Rotator());
    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
        W->RebaseResetSubject(Pawn);

    if (Pawn->Combat)
    {
        Pawn->Combat->SetRuleSetAuthority(AnimeMMORPG::U06::ERuleSet::PvE);
        Pawn->Combat->SetInActiveMatchAuthority(false);
        Pawn->Combat->ClearCombatTimerForStaging();
    }
    if (Dungeon)
    {
        Dungeon->RegisterPlayerPawn(Pawn);
    }
}

void AU09DungeonGameMode::CompleteU07PlayerHydration(APlayerController* PC, const FU07CharacterSnapshot& Snapshot)
{
    Super::CompleteU07PlayerHydration(PC, Snapshot);
    if (!PC || !HasAuthority()) return;

    if (auto* Pawn = Cast<AU01Character>(PC->GetPawn()))
    {
        if (Pawn->Combat)
        {
            Pawn->Combat->SetRuleSetAuthority(AnimeMMORPG::U06::ERuleSet::PvE);
            Pawn->Combat->SetInActiveMatchAuthority(false);
        }
        if (Pawn->Progress)
        {
            Pawn->Progress->HydrateFromSnapshot(Snapshot, true, false);
        }
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
        {
            if (UGameInstance* GI = GetGameInstance())
            {
                if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
                {
                    if (const auto* Sess = U07->FindServerSession(PC))
                    {
                        if (!Sess->Ticket.InstanceId.IsEmpty())
                        {
                            const EU09DungeonMode ModeEnum = Sess->Ticket.InstanceMode.Equals(TEXT("story_solo"), ESearchCase::IgnoreCase)
                                ? EU09DungeonMode::StorySolo
                                : EU09DungeonMode::Group4;
                            Dungeon->ConfigureDungeonAuthority(Sess->Ticket.InstanceId, ModeEnum);
                        }
                    }
                }
            }
            Dungeon->RegisterPlayerPawn(Pawn);
        }
    }
}

void AU09DungeonGameMode::Logout(AController* Exiting)
{
    if (GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
        {
            Dungeon->HandlePlayerLogout(Exiting);
        }
    }
    Super::Logout(Exiting);
}
