#include "U08PvEGameMode.h"
#include "U08PvEWorldSubsystem.h"
#include "U08PlayerProgressComponent.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U07/U07BackendSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

AU08PvEGameMode::AU08PvEGameMode()
{
    // Inherits DefaultPawnClass (BP_U01Character), PlayerControllerClass (BP_U01Controller), HUDClass (AU03EncounterHUD).
}

void AU08PvEGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    // Call AGameModeBase::PreLogin directly to avoid AU03EncounterGameMode's 4-station cap,
    // while keeping U07 HMAC offline verification identically enforced.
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

void AU08PvEGameMode::RestartPlayer(AController* Controller)
{
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
        {
            if (U07->IsServerPersistenceEnabled() && U07->IsControllerPendingHydration(Controller))
                return; // Defer spawn until Backend claim-character succeeds (0 surviving pawn on reject).
        }
    }

    AGameModeBase::RestartPlayer(Controller);
    auto* PC = Cast<AU01PlayerController>(Controller);
    auto* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    if (!Pawn) return;

    FString AnchorId = TEXT("U08_HUB_GATE");
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UU07BackendSubsystem* U07 = GI->GetSubsystem<UU07BackendSubsystem>())
        {
            if (const auto* Sess = U07->FindServerSession(Controller))
            {
                if (!Sess->Snapshot.RespawnAnchorId.IsEmpty())
                    AnchorId = Sess->Snapshot.RespawnAnchorId;
            }
        }
    }

    FTransform SpawnX(FRotator::ZeroRotator, FVector(-1800., 0., 98.15));
    FString CpName;
    if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
    {
        PvE->FindCheckpointTransform(AnchorId, SpawnX, CpName);
        PvE->RegisterPlayerPawn(Pawn);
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
}

void AU08PvEGameMode::Logout(AController* Exiting)
{
    Super::Logout(Exiting);
}
