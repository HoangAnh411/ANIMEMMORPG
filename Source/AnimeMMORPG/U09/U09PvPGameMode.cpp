#include "U09PvPGameMode.h"
#include "U09PvPMatchSubsystem.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U07/U07BackendSubsystem.h"
#include "U08/U08PlayerProgressComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AU09PvPGameMode::AU09PvPGameMode()
{
    // Inherits DefaultPawnClass (BP_U01Character), PlayerControllerClass (BP_U01Controller), HUDClass (AU03EncounterHUD).
}

void AU09PvPGameMode::BeginPlay()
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
                FString ServerRole = TEXT("pvp");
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

    if (auto* PvP = GetWorld() ? GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>() : nullptr)
    {
        FString ParsedInst = UGameplayStatics::ParseOption(OptionsString, TEXT("InstanceId"));
        PvP->ConfigureMatchAuthority(ParsedInst);
    }
}

void AU09PvPGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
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

void AU09PvPGameMode::RestartPlayer(AController* Controller)
{
    FString ParsedInst = UGameplayStatics::ParseOption(OptionsString, TEXT("InstanceId"));
    FString CharId;
    const FU07CharacterSnapshot* OriginalSnapPtr = nullptr;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
        {
            if (U07->IsServerPersistenceEnabled())
            {
                if (U07->IsControllerPendingHydration(Controller))
                    return; // Defer spawn until claim-character hydration completes.
                if (const auto* Sess = U07->FindServerSession(Controller))
                {
                    if (!Sess->Ticket.InstanceId.IsEmpty()) ParsedInst = Sess->Ticket.InstanceId;
                    CharId = Sess->Snapshot.CharacterId;
                    OriginalSnapPtr = &Sess->Snapshot;
                }
            }
        }
    }

    auto* PvP = GetWorld() ? GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>() : nullptr;
    if (PvP && !ParsedInst.IsEmpty())
    {
        PvP->ConfigureMatchAuthority(ParsedInst);
    }
    if (PvP && !CharId.IsEmpty() && PvP->TryReclaimDisconnectedPawn(Controller, CharId))
    {
        return; // Possessed preserved live pawn — never spawn a 2nd pawn!
    }

    AGameModeBase::RestartPlayer(Controller);
    auto* PC = Cast<AU01PlayerController>(Controller);
    auto* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    if (!Pawn || !PvP) return;

    if (OriginalSnapPtr && Pawn->Progress)
    {
        Pawn->Progress->HydrateFromSnapshot(*OriginalSnapPtr, false, false);
    }
    PvP->RegisterFighterPawn(Pawn, OriginalSnapPtr);
}

void AU09PvPGameMode::CompleteU07PlayerHydration(APlayerController* PC, const FU07CharacterSnapshot& Snapshot)
{
    if (!PC || !HasAuthority()) return;

    auto* PvP = GetWorld() ? GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>() : nullptr;
    if (PvP)
    {
        FString ParsedInst;
        if (UGameInstance* GI = GetGameInstance())
        {
            if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
            {
                if (const auto* Sess = U07->FindServerSession(PC))
                {
                    if (!Sess->Ticket.InstanceId.IsEmpty()) ParsedInst = Sess->Ticket.InstanceId;
                }
            }
        }
        if (!ParsedInst.IsEmpty()) PvP->ConfigureMatchAuthority(ParsedInst);

        // Check reconnect FIRST before Super::CompleteU07PlayerHydration resets HP to MaxHP!
        if (PvP->TryReclaimDisconnectedPawn(PC, Snapshot.CharacterId))
        {
            if (PC->PlayerState && !Snapshot.Name.IsEmpty())
            {
                PC->PlayerState->SetPlayerName(Snapshot.Name);
            }
            return;
        }
    }

    Super::CompleteU07PlayerHydration(PC, Snapshot);
    if (!PvP) return;

    auto* Pawn = Cast<AU01Character>(PC->GetPawn());
    if (!Pawn)
    {
        AGameModeBase::RestartPlayer(PC);
        Pawn = Cast<AU01Character>(PC->GetPawn());
    }
    if (!Pawn) return;

    if (Pawn->Progress)
    {
        Pawn->Progress->HydrateFromSnapshot(Snapshot, false, false);
    }
    PvP->RegisterFighterPawn(Pawn, &Snapshot);
}

void AU09PvPGameMode::Logout(AController* Exiting)
{
    if (GetWorld())
    {
        if (auto* PvP = GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())
        {
            PvP->HandlePlayerLogout(Exiting);
        }
    }
    Super::Logout(Exiting);
}
