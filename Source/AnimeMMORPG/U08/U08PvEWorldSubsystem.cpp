#include "U08PvEWorldSubsystem.h"
#include "U08PvEMonster.h"
#include "U08PlayerProgressComponent.h"
#include "U08PvETypes.h"
#include "U09/U09DungeonWorldSubsystem.h"
#include "U09/U09PvPMatchSubsystem.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "U07/U07BackendSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogU08PvE, Log, All);

using namespace AnimeMMORPG::U06;
using namespace AnimeMMORPG::U08;

namespace
{
bool IsSkillAllowedForProfession(int32 SkillCode, EProfession Prof)
{
    if (SkillCode == static_cast<int32>(CoXaCode::BanThuong)) return false; // 5000 basic attack is never upgradeable.
    if (Prof == EProfession::KiemVu)
    {
        FSkillRegistry Reg;
        RegisterKiemVuCatalog(Reg);
        const auto* Def = Reg.FindByCode(static_cast<uint32>(SkillCode));
        return Def && Def->Profession == EProfession::KiemVu && !Def->bIsNormalAttack;
    }
    if (Prof == EProfession::CoXa)
    {
        FSkillRegistry Reg;
        RegisterCoXaCatalog(Reg);
        const auto* Def = Reg.FindByCode(static_cast<uint32>(SkillCode));
        return Def && Def->Profession == EProfession::CoXa && !Def->bIsNormalAttack;
    }
    return false;
}

int32 FindFirstFreeSlot(const TArray<FU07ItemInstance>& Items, const FString& Container, int32 MaxSlots)
{
    TSet<int32> Used;
    for (const auto& It : Items)
    {
        if (It.Container == Container && It.bHasSlotIndex)
            Used.Add(It.SlotIndex);
    }
    for (int32 Slot = 0; Slot < MaxSlots; ++Slot)
    {
        if (!Used.Contains(Slot)) return Slot;
    }
    return INDEX_NONE;
}

constexpr int32 U08BagMaxSlots = 80;
constexpr int32 U08BankMaxSlots = 160;

bool IsSlotValidForEquipDef(const FU08ItemDefinition& Def, int32 TargetSlot)
{
    if (Def.EquipSlot < 0) return false;
    if (Def.EquipSlot == 6) return TargetSlot == 6 || TargetSlot == 7;
    return TargetSlot == Def.EquipSlot;
}

bool IsInSafeZoneAndOOC(const AU01Character* Pawn, double Now, FString& OutErrorCode)
{
    if (!Pawn || !Pawn->Combat)
    {
        OutErrorCode = TEXT("ERR_SAFE_ZONE_REQUIRED");
        return false;
    }
    const auto& Load = Pawn->Combat->GetU06Loadout();
    if (!Load.bInSafeZone)
    {
        OutErrorCode = TEXT("ERR_SAFE_ZONE_REQUIRED");
        return false;
    }
    if (Now < Load.OutOfCombatReadyAt)
    {
        OutErrorCode = TEXT("ERR_IN_COMBAT");
        return false;
    }
    return true;
}

bool IsBlockedByPvPOrActiveMatch(const AU01Character* Pawn)
{
    if (!Pawn || !Pawn->Combat) return false;
    if (UU09PvPMatchSubsystem::ForSubject(Pawn)) return true;
    const auto& Load = Pawn->Combat->GetU06Loadout();
    return Load.RuleSet == static_cast<uint8>(ERuleSet::PvP) || Load.bInActiveMatch;
}

FString ResolveCharacterId(const AU01Character* Pawn)
{
    if (!Pawn) return FString();
    if (Pawn->U07Identity.bHasPersistenceIdentity && !Pawn->U07Identity.CharacterId.IsEmpty())
        return Pawn->U07Identity.CharacterId;
    return Pawn->NetworkPawnId.IsValid() ? Pawn->NetworkPawnId.ToString() : Pawn->GetName();
}

UU07BackendSubsystem* GetActiveU07Backend(const UWorld* World)
{
    if (!World || !World->GetGameInstance()) return nullptr;
    UU07BackendSubsystem* Sub = World->GetGameInstance()->GetSubsystem<UU07BackendSubsystem>();
    return (Sub && Sub->IsServerPersistenceEnabled()) ? Sub : nullptr;
}
} // namespace

bool UU08PvEWorldSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UU08PvEWorldSubsystem::Deinitialize()
{
    for (auto& Pair : MonsterDamageHandles)
    {
        if (AActor* A = Pair.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDamageApplied.Remove(Pair.Value);
    }
    for (auto& Pair : MonsterDefeatHandles)
    {
        if (AActor* A = Pair.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDefeated.Remove(Pair.Value);
    }
    for (auto& Pair : PlayerDefeatHandles)
    {
        if (AActor* A = Pair.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDefeated.Remove(Pair.Value);
    }
    MonsterDamageHandles.Empty();
    MonsterDefeatHandles.Empty();
    PlayerDefeatHandles.Empty();
    Monsters.Empty();
    Checkpoints.Empty();
    Storages.Empty();
    LootDrops.Empty();
    Super::Deinitialize();
}

void UU08PvEWorldSubsystem::RegisterMonster(AU08PvEMonster* Monster)
{
    if (!Monster || !Monster->HasAuthority()) return;
    Monsters.AddUnique(Monster);
    if (Monster->Vital)
    {
        if (!MonsterDamageHandles.Contains(Monster))
        {
            MonsterDamageHandles.Add(Monster,
                Monster->Vital->OnAuthorityDamageApplied.AddUObject(this, &UU08PvEWorldSubsystem::HandleMonsterDamage));
        }
        if (!MonsterDefeatHandles.Contains(Monster))
        {
            MonsterDefeatHandles.Add(Monster,
                Monster->Vital->OnAuthorityDefeated.AddUObject(this, &UU08PvEWorldSubsystem::HandleMonsterDefeated));
        }
    }
}

void UU08PvEWorldSubsystem::UnregisterMonster(AU08PvEMonster* Monster)
{
    if (!Monster) return;
    Monsters.RemoveAll([Monster](const TWeakObjectPtr<AU08PvEMonster>& W) { return !W.IsValid() || W.Get() == Monster; });
    if (FDelegateHandle* H = MonsterDamageHandles.Find(Monster))
    {
        if (Monster->Vital) Monster->Vital->OnAuthorityDamageApplied.Remove(*H);
        MonsterDamageHandles.Remove(Monster);
    }
    if (FDelegateHandle* H = MonsterDefeatHandles.Find(Monster))
    {
        if (Monster->Vital) Monster->Vital->OnAuthorityDefeated.Remove(*H);
        MonsterDefeatHandles.Remove(Monster);
    }
}

void UU08PvEWorldSubsystem::RegisterCheckpoint(AU08CheckpointActor* Checkpoint)
{
    if (Checkpoint && Checkpoint->HasAuthority()) Checkpoints.AddUnique(Checkpoint);
}

void UU08PvEWorldSubsystem::UnregisterCheckpoint(AU08CheckpointActor* Checkpoint)
{
    Checkpoints.RemoveAll([Checkpoint](const TWeakObjectPtr<AU08CheckpointActor>& W) { return !W.IsValid() || W.Get() == Checkpoint; });
}

void UU08PvEWorldSubsystem::RegisterStorage(AU08StorageActor* Storage)
{
    if (Storage && Storage->HasAuthority()) Storages.AddUnique(Storage);
}

void UU08PvEWorldSubsystem::UnregisterStorage(AU08StorageActor* Storage)
{
    Storages.RemoveAll([Storage](const TWeakObjectPtr<AU08StorageActor>& W) { return !W.IsValid() || W.Get() == Storage; });
}

void UU08PvEWorldSubsystem::RegisterLootDrop(AU08LootDropActor* Drop)
{
    if (Drop && Drop->HasAuthority()) LootDrops.AddUnique(Drop);
}

void UU08PvEWorldSubsystem::UnregisterLootDrop(AU08LootDropActor* Drop)
{
    LootDrops.RemoveAll([Drop](const TWeakObjectPtr<AU08LootDropActor>& W) { return !W.IsValid() || W.Get() == Drop; });
}

void UU08PvEWorldSubsystem::RegisterPlayerPawn(AU01Character* Pawn)
{
    if (!Pawn || !Pawn->HasAuthority() || Pawn->IsA<AU03Monster>()) return;
    if (Pawn->Vital && !PlayerDefeatHandles.Contains(Pawn))
    {
        PlayerDefeatHandles.Add(Pawn,
            Pawn->Vital->OnAuthorityDefeated.AddUObject(this, &UU08PvEWorldSubsystem::HandlePlayerDefeated));
    }
    EnsureLocalSnapshotHydrated(Pawn);
}

bool UU08PvEWorldSubsystem::ForSubject(const AActor* Subject)
{
    if (!Subject || !Subject->GetWorld()) return false;
    if (const auto* PvP = Subject->GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>(); PvP && PvP->IsPvPWorldActive())
        return false;
    if (const auto* Dungeon = Subject->GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>(); Dungeon && Dungeon->IsDungeonActive())
        return false;
    if (Subject->IsA<AU08PvEMonster>()) return true;
    const auto* PvE = Subject->GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>();
    return PvE && PvE->HasPvEContent() && Subject->IsA<AU01Character>() && !Subject->IsA<AU03Monster>();
}

bool UU08PvEWorldSubsystem::CanDamage(const AActor* Source, const AActor* Target)
{
    if (!Source || !Target || Source == Target) return false;
    const auto* SrcMob = Cast<AU08PvEMonster>(Source);
    const auto* TgtMob = Cast<AU08PvEMonster>(Target);
    // Strict PvE-only gate: exactly one side must be AU08PvEMonster, the other a non-monster AU01Character.
    if ((SrcMob != nullptr) == (TgtMob != nullptr)) return false;

    const AU08PvEMonster* Mob = SrcMob ? SrcMob : TgtMob;
    const AU01Character* Player = Cast<AU01Character>(SrcMob ? Target : Source);
    if (!Mob || !Player || Player->IsA<AU03Monster>()) return false;

    // Returning or defeated monsters are strictly invulnerable and cannot deal damage.
    if (Mob->IsReturning() || Mob->IsDefeatedState()) return false;
    // Players inside Safe Zone cannot engage or be damaged by PvE monsters.
    if (Player->Combat && Player->Combat->GetU06Loadout().bInSafeZone) return false;

    return true;
}

void UU08PvEWorldSubsystem::BeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet)
{
    if (Monsters.IsEmpty()) return;
    for (int32 I = Monsters.Num() - 1; I >= 0; --I)
    {
        if (AU08PvEMonster* M = Monsters[I].Get())
            M->StepBeforeContacts(At, Feet);
        else
            Monsters.RemoveAtSwap(I);
    }
}

void UU08PvEWorldSubsystem::AfterBarrier(double At)
{
    if (Monsters.IsEmpty()) return;
    for (int32 I = Monsters.Num() - 1; I >= 0; --I)
    {
        if (AU08PvEMonster* M = Monsters[I].Get())
            M->StepAfterBarrier(At);
        else
            Monsters.RemoveAtSwap(I);
    }
}

void UU08PvEWorldSubsystem::HandleMonsterDamage(AActor* SourceActor, AActor* TargetActor, const AnimeMMORPG::U02::FDamageResult& Result, double Now)
{
    auto* Mob = Cast<AU08PvEMonster>(TargetActor);
    if (!Mob || !SourceActor || Result.Damage <= 0) return;
    Mob->RecordDamageContributor(SourceActor, Result.Damage, Now);
}

void UU08PvEWorldSubsystem::HandleMonsterDefeated(AActor* DefeatedActor, AActor* KillerActor, double Now)
{
    auto* Mob = Cast<AU08PvEMonster>(DefeatedActor);
    if (!Mob || !Mob->HasAuthority()) return;

    // Snapshot contributors BEFORE HandleDefeatedAt / ClearDamageContributors.
    TArray<AU01Character*> EligiblePlayers;
    const FVector MobPos = Mob->GetActorLocation();
    auto Consider = [&](AActor* Actor)
    {
        auto* Player = Cast<AU01Character>(Actor);
        if (!Player || Player->IsA<AU03Monster>() || !Player->Vital || Player->Vital->GetSnapshot().bDead) return;
        if (EligiblePlayers.Contains(Player)) return;
        if (Actor == KillerActor || FVector::Dist(MobPos, Player->GetActorLocation()) <= FU08PvECatalog::QuestShareRadiusCm)
        {
            EligiblePlayers.Add(Player);
        }
    };
    Consider(KillerActor);
    for (const auto& Pair : Mob->GetDamageContributors())
    {
        if (Pair.Value > 0) Consider(Pair.Key.Get());
    }

    Mob->HandleDefeatedAt(Now);
    Mob->ClearDamageContributors();

    const bool bIsElite = (Mob->ArchetypeId == TEXT("U08_ELITE"));
    for (AU01Character* Player : EligiblePlayers)
    {
        RegisterPlayerPawn(Player);
        GrantMonsterKillXp(Player, Mob);
        SpawnDropForPlayer(Player, Mob, Now);
        if (bIsElite)
        {
            GrantEliteVictoryReward(Player, Mob);
        }
    }

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("mobSpawnId"), Mob->MobSpawnId);
    J->SetStringField(TEXT("archetypeId"), Mob->ArchetypeId);
    J->SetNumberField(TEXT("deathGeneration"), double(Mob->DeathGeneration));
    J->SetNumberField(TEXT("eligiblePlayers"), EligiblePlayers.Num());
    EmitPvEEvent(TEXT("MonsterDefeated"), J);
}

void UU08PvEWorldSubsystem::HandlePlayerDefeated(AActor* DefeatedActor, AActor* /*KillerActor*/, double Now)
{
    auto* Player = Cast<AU01Character>(DefeatedActor);
    if (!Player || !Player->HasAuthority() || Player->IsA<AU03Monster>() || !Player->Progress) return;

    FTransform CpX;
    FString CpName = TEXT("Cong Trung Tam An Toan");
    FindCheckpointTransform(Player->Progress->GetSummary().RespawnAnchorId, CpX, CpName);
    Player->Progress->SetRespawnStateAuthority(true, Now + RespawnDelaySeconds, CpName);
    Player->Progress->PushErrorBannerAuthority(
        TEXT("INFO_PLAYER_DEFEATED"),
        FString::Printf(TEXT("Ban da guc nga. Nhan Hoi sinh de quay ve %s."), *CpName),
        EErrorSeverity::Warning);

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("characterId"), ResolveCharacterId(Player));
    J->SetStringField(TEXT("respawnAnchor"), Player->Progress->GetSummary().RespawnAnchorId);
    EmitPvEEvent(TEXT("PlayerDefeated"), J);
}

bool UU08PvEWorldSubsystem::HandlePlayerRespawn(AU01Character* Pawn)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Vital || !Pawn->Combat || !Pawn->Progress) return false;
    if (!Pawn->Vital->GetSnapshot().bDead && !Pawn->Progress->GetRespawnState().bAwaitingRespawn) return false;

    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
    if (Now < Pawn->Progress->GetRespawnState().RespawnReadyAtServerSeconds)
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_RESPAWN_COOLDOWN"), FString(), EErrorSeverity::Warning);
        return false;
    }

    FTransform RespawnX(FRotator::ZeroRotator, FVector(-1800., 0., 98.15));
    FString CpName = TEXT("Cong Trung Tam An Toan");
    FindCheckpointTransform(Pawn->Progress->GetSummary().RespawnAnchorId, RespawnX, CpName);

    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
    {
        W->DrainAt(Now);
        W->RevokeAllForBuildSwitch(Pawn->NetworkPawnId, Now);
    }

    Pawn->Combat->ResetEncounterCombat(Now);
    Pawn->GetU01Movement()->ResetEncounterMotor();
    Pawn->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated, false);
    Pawn->SetActorTransform(RespawnX, false, nullptr, ETeleportType::TeleportPhysics);
    if (auto* PC = Cast<APlayerController>(Pawn->GetController()))
    {
        PC->SetControlRotation(RespawnX.Rotator());
    }
    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
    {
        W->RebaseResetSubject(Pawn);
    }

    Pawn->Progress->RefreshEffectiveVitalStats(false);
    Pawn->Progress->SetRespawnStateAuthority(false, 0., CpName);
    Pawn->Combat->ClearCombatTimerForStaging();

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("characterId"), ResolveCharacterId(Pawn));
    J->SetStringField(TEXT("anchorId"), Pawn->Progress->GetSummary().RespawnAnchorId);
    J->SetStringField(TEXT("location"), RespawnX.GetLocation().ToString());
    EmitPvEEvent(TEXT("PlayerRespawned"), J);
    return true;
}

bool UU08PvEWorldSubsystem::FindCheckpointTransform(const FString& AnchorId, FTransform& OutTransform, FString& OutDisplayName) const
{
    AU08CheckpointActor* DefaultHub = nullptr;
    for (const auto& Weak : Checkpoints)
    {
        AU08CheckpointActor* Cp = Weak.Get();
        if (!Cp) continue;
        if (!AnchorId.IsEmpty() && Cp->AnchorId == AnchorId)
        {
            OutTransform = Cp->GetRespawnTransform();
            OutDisplayName = Cp->DisplayName;
            return true;
        }
        if (Cp->bIsDefaultHub || Cp->AnchorId == TEXT("U08_HUB_GATE"))
        {
            DefaultHub = Cp;
        }
    }
    if (DefaultHub)
    {
        OutTransform = DefaultHub->GetRespawnTransform();
        OutDisplayName = DefaultHub->DisplayName;
        return true;
    }
    if (const auto* AnchorDef = FU08PvECatalog::Get().FindAnchor(AnchorId.IsEmpty() ? TEXT("U08_HUB_GATE") : AnchorId))
    {
        OutTransform = FTransform(FRotator(0., AnchorDef->FallbackYaw, 0.), AnchorDef->FallbackPosCm);
        OutDisplayName = AnchorDef->DisplayName;
        return true;
    }
    OutTransform = FTransform(FRotator::ZeroRotator, FVector(-1800., 0., 98.15));
    OutDisplayName = TEXT("Cong Trung Tam An Toan");
    return false;
}

bool UU08PvEWorldSubsystem::IsPlayerNearStorage(const AU01Character* Pawn, double MaxDistanceCm) const
{
    if (!Pawn) return false;
    const FVector Pos = Pawn->GetActorLocation();
    for (const auto& Weak : Storages)
    {
        if (const AU08StorageActor* S = Weak.Get())
        {
            if (FVector::Dist2D(Pos, S->GetActorLocation()) <= MaxDistanceCm) return true;
        }
    }
    return false;
}

FString UU08PvEWorldSubsystem::BuildNearestInteractPrompt(const AU01Character* Pawn) const
{
    if (!Pawn || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead) return FString();
    const FVector Pos = Pawn->GetActorLocation();
    const FString CharId = ResolveCharacterId(Pawn);

    AU08LootDropActor* BestDrop = nullptr;
    double BestDist = InteractRangeCm + 1.;
    for (const auto& Weak : LootDrops)
    {
        AU08LootDropActor* D = Weak.Get();
        if (!D || D->bClaimed) continue;
        if (!D->OwnerCharacterId.IsEmpty() && D->OwnerCharacterId != CharId) continue;
        const double Dist = FVector::Dist2D(Pos, D->GetActorLocation());
        if (Dist <= InteractRangeCm && Dist < BestDist) { BestDist = Dist; BestDrop = D; }
    }
    if (BestDrop) return BestDrop->BuildPromptText();

    for (const auto& Weak : Checkpoints)
    {
        if (const AU08CheckpointActor* Cp = Weak.Get())
        {
            if (FVector::Dist2D(Pos, Cp->GetActorLocation()) <= InteractRangeCm)
                return FString::Printf(TEXT("[G] Kich hoat Checkpoint: %s"), *Cp->DisplayName);
        }
    }
    for (const auto& Weak : Storages)
    {
        if (const AU08StorageActor* S = Weak.Get())
        {
            if (FVector::Dist2D(Pos, S->GetActorLocation()) <= InteractRangeCm)
                return FString::Printf(TEXT("[G] Mo %s"), *S->DisplayName);
        }
    }
    return FString();
}

bool UU08PvEWorldSubsystem::HandlePlayerInteract(AU01Character* Pawn)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead) return false;
    RegisterPlayerPawn(Pawn);

    const FVector Pos = Pawn->GetActorLocation();
    const FString CharId = ResolveCharacterId(Pawn);

    // 1. Priority: nearest eligible ground loot drop.
    AU08LootDropActor* BestDrop = nullptr;
    double BestDropDist = InteractRangeCm + 1.;
    for (const auto& Weak : LootDrops)
    {
        AU08LootDropActor* D = Weak.Get();
        if (!D || D->bClaimed || D->bClaimInFlight) continue;
        if (!D->OwnerCharacterId.IsEmpty() && D->OwnerCharacterId != CharId) continue;
        const double Dist = FVector::Dist2D(Pos, D->GetActorLocation());
        if (Dist <= InteractRangeCm && Dist < BestDropDist) { BestDropDist = Dist; BestDrop = D; }
    }
    if (BestDrop) return TryPickupLootDrop(Pawn, BestDrop);

    // 2. Priority: nearest Checkpoint pillar.
    AU08CheckpointActor* BestCp = nullptr;
    double BestCpDist = InteractRangeCm + 1.;
    for (const auto& Weak : Checkpoints)
    {
        AU08CheckpointActor* Cp = Weak.Get();
        if (!Cp) continue;
        const double Dist = FVector::Dist2D(Pos, Cp->GetActorLocation());
        if (Dist <= InteractRangeCm && Dist < BestCpDist) { BestCpDist = Dist; BestCp = Cp; }
    }
    if (BestCp) return TryActivateCheckpoint(Pawn, BestCp);

    // 3. Priority: nearest Storage chest.
    for (const auto& Weak : Storages)
    {
        AU08StorageActor* S = Weak.Get();
        if (S && FVector::Dist2D(Pos, S->GetActorLocation()) <= InteractRangeCm)
        {
            return TryOpenStorage(Pawn, S);
        }
    }
    return false;
}

void UU08PvEWorldSubsystem::GrantMonsterKillXp(AU01Character* Player, AU08PvEMonster* Monster)
{
    if (!Player || !Monster || !Player->Progress) return;
    const FU08MonsterArchetypeDef* Def = Monster->GetArchetypeDef();
    if (!Def || Def->RewardXp <= 0) return;

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeGrantXp(Def->RewardXp));

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Player->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("xp:%s:%u:char:%s"),
                *Monster->MobSpawnId, Monster->DeathGeneration, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("reward_grant");
            Req.Reason = FString::Printf(TEXT("u08_kill_xp_%s"), *Monster->ArchetypeId);
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Player);
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                    {
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                    }
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return;
        }
    }

    FString ErrCode;
    ApplyLocalOpsToPawn(Player, Ops, false, ErrCode);
}

void UU08PvEWorldSubsystem::GrantEliteVictoryReward(AU01Character* Player, AU08PvEMonster* Monster)
{
    if (!Player || !Monster || !Player->Progress) return;

    // Elite Victory Reward uses allow_overflow = true so full 80/80 bag routes safely into reward_overflow (U08.05).
    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeGrantItem(TEXT("EQ_ELITE_RING_01"), 1, true));
    Ops.Add(FU07TransactionOp::MakeGrantItem(TEXT("MAT_ELITE_CORE_01"), 1, true));

    const int32 BagCountBefore = Player->Progress->CountItemsInContainer(TEXT("bag"));

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Player->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("reward:elite:%s:%u:char:%s"),
                *Monster->MobSpawnId, Monster->DeathGeneration, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("reward_grant");
            Req.Reason = TEXT("u08_elite_victory_reward");
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Player);
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                    {
                        const int32 OverflowBefore = WeakPawn.IsValid() && WeakPawn->Progress
                            ? WeakPawn->Progress->CountItemsInContainer(TEXT("reward_overflow")) : 0;
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                        if (WeakPawn.IsValid() && WeakPawn->Progress
                            && WeakPawn->Progress->CountItemsInContainer(TEXT("reward_overflow")) > OverflowBefore)
                        {
                            WeakPawn->Progress->PushErrorBannerAuthority(TEXT("INFO_REWARD_OVERFLOW"), FString(), EErrorSeverity::Warning);
                        }
                    }
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return;
        }
    }

    const int32 OverflowBefore = Player->Progress->CountItemsInContainer(TEXT("reward_overflow"));
    FString ErrCode;
    if (ApplyLocalOpsToPawn(Player, Ops, false, ErrCode))
    {
        const int32 OverflowAfter = Player->Progress->CountItemsInContainer(TEXT("reward_overflow"));
        if (OverflowAfter > OverflowBefore || BagCountBefore >= U08BagMaxSlots)
        {
            Player->Progress->PushErrorBannerAuthority(TEXT("INFO_REWARD_OVERFLOW"), FString(), EErrorSeverity::Warning);
        }
    }
}

AU08LootDropActor* UU08PvEWorldSubsystem::SpawnDropForPlayer(AU01Character* Player, AU08PvEMonster* Monster, double Now)
{
    if (!Player || !Monster || !GetWorld()) return nullptr;
    const FU08MonsterArchetypeDef* Def = Monster->GetArchetypeDef();
    const int64 Gold = Def ? Def->DropGold : 10;

    TArray<FU08DropItemEntry> DropItems;
    if (Monster->ArchetypeId == TEXT("U08_MELEE"))
    {
        DropItems.Add({ TEXT("MAT_SCRAP_IRON_01"), 1 });
    }
    else if (Monster->ArchetypeId == TEXT("U08_RANGED"))
    {
        DropItems.Add({ TEXT("MAT_SCRAP_IRON_01"), 2 });
        DropItems.Add({ (Monster->DeathGeneration % 2 == 1) ? TEXT("EQ_HEAD_01") : TEXT("EQ_BOOTS_01"), 1 });
    }
    else if (Monster->ArchetypeId == TEXT("U08_MOBILE"))
    {
        DropItems.Add({ TEXT("MAT_MECH_CORE_01"), 1 });
        DropItems.Add({ TEXT("EQ_HANDS_01"), 1 });
    }
    else if (Monster->ArchetypeId == TEXT("U08_ELITE"))
    {
        DropItems.Add({ TEXT("MAT_ELITE_CORE_01"), 1 });
    }

    const double HalfH = Monster->GetCapsuleComponent() ? Monster->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.;
    const FVector GroundPos = Monster->GetActorLocation() - FVector(0., 0., HalfH);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AU08LootDropActor* Drop = GetWorld()->SpawnActor<AU08LootDropActor>(AU08LootDropActor::StaticClass(), FTransform(GroundPos), Params);
    if (!Drop) return nullptr;

    Drop->InitializeDropAuthority(
        Monster->MobSpawnId,
        Monster->DeathGeneration,
        ResolveCharacterId(Player),
        Gold,
        DropItems,
        Now + LootDespawnSeconds);

    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("dropId"), Drop->DropId);
    J->SetStringField(TEXT("mobSpawnId"), Monster->MobSpawnId);
    J->SetNumberField(TEXT("gold"), double(Gold));
    J->SetNumberField(TEXT("itemEntries"), DropItems.Num());
    EmitPvEEvent(TEXT("DropSpawned"), J);
    return Drop;
}

bool UU08PvEWorldSubsystem::TryPickupLootDrop(AU01Character* Pawn, AU08LootDropActor* Drop)
{
    if (!Pawn || !Drop || Drop->bClaimed || Drop->bClaimInFlight || !Pawn->Progress) return false;

    TArray<FU07TransactionOp> Ops;
    if (Drop->GoldAmount > 0)
        Ops.Add(FU07TransactionOp::MakeGrantCurrency(TEXT("gold"), Drop->GoldAmount));
    for (const auto& Entry : Drop->Items)
    {
        // U08-Q4 hard rule: ground loot uses allow_overflow = false so full bag rejects cleanly & preserves drop!
        Ops.Add(FU07TransactionOp::MakeGrantItem(Entry.ItemDefId, Entry.Quantity, false));
    }

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            Drop->bClaimInFlight = true;
            FU07TransactionRequest Req;
            Req.IdempotencyKey = Drop->BuildDeterministicIdempotencyKey(Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("composite");
            Req.Reason = FString::Printf(TEXT("u08_pickup_%s"), *Drop->MobSpawnId);
            Req.Operations = Ops;

            TWeakObjectPtr<UU08PvEWorldSubsystem> WeakSelf(this);
            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            TWeakObjectPtr<AU08LootDropActor> WeakDrop(Drop);
            U07->CommitServerTransaction(Req,
                [WeakSelf, WeakU07, WeakPC, WeakPawn, WeakDrop](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk)
                    {
                        if (WeakU07.IsValid() && WeakPC.IsValid())
                            WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                        if (WeakDrop.IsValid())
                        {
                            WeakDrop->bClaimInFlight = false;
                            WeakDrop->bClaimed = true;
                            WeakDrop->Destroy();
                        }
                    }
                    else
                    {
                        // Preserve drop on ground on ERR_INVENTORY_FULL or transient network error (0 lost loot!).
                        if (WeakDrop.IsValid()) WeakDrop->bClaimInFlight = false;
                        if (WeakPawn.IsValid() && WeakPawn->Progress)
                        {
                            const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                            WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                        }
                    }
                });
            return true;
        }
    }

    FString ErrCode;
    if (!ApplyLocalOpsToPawn(Pawn, Ops, false, ErrCode))
    {
        Pawn->Progress->PushErrorBannerAuthority(ErrCode, FString(), EErrorSeverity::Error);
        auto J = MakeShared<FJsonObject>();
        J->SetStringField(TEXT("dropId"), Drop->DropId);
        J->SetStringField(TEXT("errorCode"), ErrCode);
        EmitPvEEvent(TEXT("DropRejected"), J);
        return false;
    }

    Drop->bClaimed = true;
    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("dropId"), Drop->DropId);
    J->SetStringField(TEXT("characterId"), ResolveCharacterId(Pawn));
    EmitPvEEvent(TEXT("DropPickedUp"), J);
    Drop->Destroy();
    return true;
}

bool UU08PvEWorldSubsystem::TryActivateCheckpoint(AU01Character* Pawn, AU08CheckpointActor* Checkpoint)
{
    if (!Pawn || !Checkpoint || !Pawn->Progress) return false;
    const FString MapPath = TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice");
    const FTransform RespawnX = Checkpoint->GetRespawnTransform();

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeUpdateRespawn(MapPath, Checkpoint->AnchorId, RespawnX.GetLocation(), RespawnX.Rotator().Yaw));

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("respawn:%s:v:%d:char:%s"),
                *Checkpoint->AnchorId, Sess->Snapshot.StateVersion, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("respawn_update");
            Req.Reason = FString::Printf(TEXT("u08_checkpoint_%s"), *Checkpoint->AnchorId);
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            const FString CpName = Checkpoint->DisplayName;
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn, CpName](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                    {
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                        if (WeakPawn.IsValid() && WeakPawn->Progress)
                            WeakPawn->Progress->PushErrorBannerAuthority(TEXT("INFO_CHECKPOINT_SAVED"),
                                FString::Printf(TEXT("Da luu diem hoi sinh: %s."), *CpName), EErrorSeverity::Info);
                    }
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return true;
        }
    }

    FString ErrCode;
    if (ApplyLocalOpsToPawn(Pawn, Ops, false, ErrCode))
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("INFO_CHECKPOINT_SAVED"),
            FString::Printf(TEXT("Da luu diem hoi sinh: %s."), *Checkpoint->DisplayName), EErrorSeverity::Info);
        auto J = MakeShared<FJsonObject>();
        J->SetStringField(TEXT("anchorId"), Checkpoint->AnchorId);
        J->SetStringField(TEXT("characterId"), ResolveCharacterId(Pawn));
        EmitPvEEvent(TEXT("CheckpointActivated"), J);
        return true;
    }
    return false;
}

bool UU08PvEWorldSubsystem::TryOpenStorage(AU01Character* Pawn, AU08StorageActor* Storage)
{
    if (!Pawn || !Storage || !Pawn->Progress) return false;
    Pawn->Progress->PushErrorBannerAuthority(
        TEXT("INFO_STORAGE_OPEN"),
        FString::Printf(TEXT("Dang mo %s — Nhan [I] de cat/rut do & nhan thuong tran."), *Storage->DisplayName),
        EErrorSeverity::Info);
    return true;
}

bool UU08PvEWorldSubsystem::HandleUpgradeSkill(AU01Character* Pawn, int32 SkillCode)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead) return false;
    if (IsBlockedByPvPOrActiveMatch(Pawn))
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_FORBIDDEN_IN_PVP"), FString(), EErrorSeverity::Error);
        return false;
    }
    RegisterPlayerPawn(Pawn);

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeUpgradeSkill(SkillCode, 1));

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            const int32 CurRank = Pawn->Progress->GetSkillRankForCode(SkillCode);
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("skill:upgrade:%d:to:%d:v:%d:char:%s"),
                SkillCode, CurRank + 1, Sess->Snapshot.StateVersion, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("build_switch");
            Req.Reason = FString::Printf(TEXT("u08_upgrade_%d"), SkillCode);
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return true;
        }
    }

    FString ErrCode;
    if (!ApplyLocalOpsToPawn(Pawn, Ops, false, ErrCode))
    {
        Pawn->Progress->PushErrorBannerAuthority(ErrCode, FString(), EErrorSeverity::Error);
        return false;
    }
    return true;
}

bool UU08PvEWorldSubsystem::HandleRespecSkills(AU01Character* Pawn)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead) return false;
    if (IsBlockedByPvPOrActiveMatch(Pawn))
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_FORBIDDEN_IN_PVP"), FString(), EErrorSeverity::Error);
        return false;
    }
    RegisterPlayerPawn(Pawn);

    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
    FString GateErr;
    if (!IsInSafeZoneAndOOC(Pawn, Now, GateErr))
    {
        Pawn->Progress->PushErrorBannerAuthority(GateErr, FString(), EErrorSeverity::Error);
        return false;
    }

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeRespecSkills());

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("skill:respec:v:%d:char:%s"),
                Sess->Snapshot.StateVersion, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("build_switch");
            Req.Reason = TEXT("u08_free_respec_safe_zone");
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return true;
        }
    }

    FString ErrCode;
    if (!ApplyLocalOpsToPawn(Pawn, Ops, true, ErrCode))
    {
        Pawn->Progress->PushErrorBannerAuthority(ErrCode, FString(), EErrorSeverity::Error);
        return false;
    }
    return true;
}

bool UU08PvEWorldSubsystem::HandleEquipItem(AU01Character* Pawn, const FString& ItemInstanceId, int32 TargetSlotIndex)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead || ItemInstanceId.IsEmpty()) return false;
    if (IsBlockedByPvPOrActiveMatch(Pawn))
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_FORBIDDEN_IN_PVP"), FString(), EErrorSeverity::Error);
        return false;
    }
    RegisterPlayerPawn(Pawn);

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeEquipItem(ItemInstanceId, TargetSlotIndex));

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("equip:%s:slot:%d:v:%d:char:%s"),
                *ItemInstanceId, TargetSlotIndex, Sess->Snapshot.StateVersion, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("item_move");
            Req.Reason = TEXT("u08_equip_item");
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return true;
        }
    }

    FString ErrCode;
    if (!ApplyLocalOpsToPawn(Pawn, Ops, false, ErrCode))
    {
        Pawn->Progress->PushErrorBannerAuthority(ErrCode, FString(), EErrorSeverity::Error);
        return false;
    }
    return true;
}

bool UU08PvEWorldSubsystem::HandleMoveItem(AU01Character* Pawn, const FString& ItemInstanceId, const FString& TargetContainer, int32 TargetSlotIndex)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead || ItemInstanceId.IsEmpty()) return false;
    if (IsBlockedByPvPOrActiveMatch(Pawn))
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_FORBIDDEN_IN_PVP"), FString(), EErrorSeverity::Error);
        return false;
    }
    if (TargetContainer != TEXT("bag") && TargetContainer != TEXT("bank") && TargetContainer != TEXT("equipped"))
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_VALIDATION"), TEXT("Kho dich khong hop le."), EErrorSeverity::Error);
        return false;
    }
    RegisterPlayerPawn(Pawn);

    int32 ResolvedSlot = TargetSlotIndex;
    if (ResolvedSlot < 0 && (TargetContainer == TEXT("bag") || TargetContainer == TEXT("bank")))
    {
        const int32 Cap = (TargetContainer == TEXT("bank")) ? U08BankMaxSlots : U08BagMaxSlots;
        TSet<int32> Used;
        for (const auto& It : Pawn->Progress->GetItems())
        {
            if (It.Container == TargetContainer && It.bHasSlotIndex && It.SlotIndex >= 0)
                Used.Add(It.SlotIndex);
        }
        ResolvedSlot = INDEX_NONE;
        for (int32 S = 0; S < Cap; ++S)
        {
            if (!Used.Contains(S)) { ResolvedSlot = S; break; }
        }
        if (ResolvedSlot == INDEX_NONE)
        {
            Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_INVENTORY_FULL"), FString(), EErrorSeverity::Error);
            return false;
        }
    }

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeMoveItem(ItemInstanceId, TargetContainer, ResolvedSlot));

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("move:%s:to:%s:%d:v:%d:char:%s"),
                *ItemInstanceId, *TargetContainer, ResolvedSlot, Sess->Snapshot.StateVersion, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("item_move");
            Req.Reason = TEXT("u08_move_item");
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return true;
        }
    }

    FString ErrCode;
    if (!ApplyLocalOpsToPawn(Pawn, Ops, false, ErrCode))
    {
        Pawn->Progress->PushErrorBannerAuthority(ErrCode, FString(), EErrorSeverity::Error);
        return false;
    }
    return true;
}

bool UU08PvEWorldSubsystem::HandleClaimOverflowItem(AU01Character* Pawn, const FString& ItemInstanceId)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead || ItemInstanceId.IsEmpty()) return false;
    if (IsBlockedByPvPOrActiveMatch(Pawn))
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_FORBIDDEN_IN_PVP"), FString(), EErrorSeverity::Error);
        return false;
    }
    RegisterPlayerPawn(Pawn);

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeClaimOverflowItem(ItemInstanceId));

    if (UU07BackendSubsystem* U07 = GetActiveU07Backend(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = FString::Printf(TEXT("overflow:claim:%s:v:%d:char:%s"),
                *ItemInstanceId, Sess->Snapshot.StateVersion, *Sess->Snapshot.CharacterId);
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("item_move");
            Req.Reason = TEXT("u08_claim_overflow");
            Req.Operations = Ops;

            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            U07->CommitServerTransaction(Req,
                [WeakU07, WeakPC, WeakPawn](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return true;
        }
    }

    FString ErrCode;
    if (!ApplyLocalOpsToPawn(Pawn, Ops, false, ErrCode))
    {
        Pawn->Progress->PushErrorBannerAuthority(ErrCode, FString(), EErrorSeverity::Error);
        return false;
    }
    return true;
}

void UU08PvEWorldSubsystem::EnsureLocalSnapshotHydrated(AU01Character* Pawn)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || Pawn->Progress->GetSummary().bHydrated) return;
    if (GetActiveU07Backend(GetWorld())) return; // Wait for Backend hydration when U07 persistence is enabled.

    FU07CharacterSnapshot Snap;
    Snap.CharacterId = ResolveCharacterId(Pawn);
    Snap.Name = Pawn->GetName();
    Snap.Profession = Pawn->Combat ? Pawn->Combat->GetU06Loadout().Profession : 0;
    Snap.SpecTag = Pawn->Combat ? Pawn->Combat->GetU06Loadout().Spec : 0;
    Snap.Level = 1;
    Snap.XP = 0;
    Snap.SkillPointsUnspent = 0;
    Snap.RespawnMap = TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice");
    Snap.RespawnAnchorId = TEXT("U08_HUB_GATE");

    FU07ItemInstance TrainWpn;
    TrainWpn.ItemInstanceId = FString::Printf(TEXT("local-wpn-%llu"), ++LocalItemSerial);
    TrainWpn.ItemDefId = (Snap.Profession == uint8(EProfession::CoXa)) ? TEXT("WPN_CX_TRAIN_01") : TEXT("WPN_KV_TRAIN_01");
    TrainWpn.Container = TEXT("equipped");
    TrainWpn.SlotIndex = 0;
    TrainWpn.bHasSlotIndex = true;
    TrainWpn.Quantity = 1;
    Snap.Items.Add(TrainWpn);

    Pawn->Progress->HydrateFromSnapshot(Snap, true, false);
}

bool UU08PvEWorldSubsystem::ApplyLocalOpsToPawn(
    AU01Character* Pawn,
    const TArray<FU07TransactionOp>& Ops,
    bool bCheckSafeZoneOOC,
    FString& OutErrorCode)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || !Pawn->Combat)
    {
        OutErrorCode = TEXT("ERR_INVALID_REQUEST");
        return false;
    }
    EnsureLocalSnapshotHydrated(Pawn);

    // Work on a full copy so multi-op transactions stay 100% atomic on error!
    FU07CharacterSnapshot Snap = Pawn->Progress->BuildSnapshotFromCurrent();
    const EProfession Prof = static_cast<EProfession>(Pawn->Combat->GetU06Loadout().Profession);
    Snap.Profession = uint8(Prof);

    for (const FU07TransactionOp& Op : Ops)
    {
        if (Op.Op == TEXT("grant_xp"))
        {
            if (Op.Amount <= 0) { OutErrorCode = TEXT("ERR_INVALID_REQUEST"); return false; }
            Snap.XP += static_cast<int32>(Op.Amount);
            while (Snap.Level < FU08PvECatalog::ClosedTestLevelCap)
            {
                const int32 Need = FU08PvECatalog::XpToNextLevel(Snap.Level);
                if (Need <= 0 || Snap.XP < Need) break;
                Snap.XP -= Need;
                ++Snap.Level;
                ++Snap.SkillPointsUnspent;
            }
            if (Snap.Level >= FU08PvECatalog::ClosedTestLevelCap) Snap.XP = 0;
        }
        else if (Op.Op == TEXT("grant_currency"))
        {
            if (Op.Amount <= 0) { OutErrorCode = TEXT("ERR_INVALID_REQUEST"); return false; }
            int64 NewGold = Snap.GetGold() + Op.Amount;
            bool bUpdated = false;
            for (auto& W : Snap.Wallets)
            {
                if (W.CurrencyCode == Op.CurrencyCode) { W.Balance = NewGold; bUpdated = true; break; }
            }
            if (!bUpdated) Snap.Wallets.Add({ Op.CurrencyCode, NewGold });
        }
        else if (Op.Op == TEXT("grant_item"))
        {
            const FU08ItemDefinition* Def = FU08PvECatalog::Get().FindItem(Op.ItemDefId);
            if (!Def || Op.Quantity <= 0) { OutErrorCode = TEXT("ERR_UNKNOWN_ITEM"); return false; }
            int32 Remaining = Op.Quantity;
            if (Def->MaxStack > 1)
            {
                for (auto& It : Snap.Items)
                {
                    if (It.Container == TEXT("bag") && It.ItemDefId == Op.ItemDefId && It.Quantity < Def->MaxStack)
                    {
                        const int32 Add = FMath::Min(Remaining, Def->MaxStack - It.Quantity);
                        It.Quantity += Add;
                        Remaining -= Add;
                        if (Remaining == 0) break;
                    }
                }
            }
            while (Remaining > 0)
            {
                const int32 StackQty = FMath::Min(Remaining, Def->MaxStack);
                const int32 FreeSlot = FindFirstFreeSlot(Snap.Items, TEXT("bag"), U08BagMaxSlots);
                if (FreeSlot != INDEX_NONE)
                {
                    FU07ItemInstance NewIt;
                    NewIt.ItemInstanceId = FString::Printf(TEXT("local-item-%llu"), ++LocalItemSerial);
                    NewIt.ItemDefId = Op.ItemDefId;
                    NewIt.Container = TEXT("bag");
                    NewIt.SlotIndex = FreeSlot;
                    NewIt.bHasSlotIndex = true;
                    NewIt.Quantity = StackQty;
                    Snap.Items.Add(NewIt);
                }
                else if (Op.bAllowOverflow)
                {
                    FU07ItemInstance NewIt;
                    NewIt.ItemInstanceId = FString::Printf(TEXT("local-ovf-%llu"), ++LocalItemSerial);
                    NewIt.ItemDefId = Op.ItemDefId;
                    NewIt.Container = TEXT("reward_overflow");
                    NewIt.bHasSlotIndex = false;
                    NewIt.Quantity = StackQty;
                    Snap.Items.Add(NewIt);
                }
                else
                {
                    OutErrorCode = TEXT("ERR_INVENTORY_FULL");
                    return false;
                }
                Remaining -= StackQty;
            }
        }
        else if (Op.Op == TEXT("move_item"))
        {
            FU07ItemInstance* Found = Snap.Items.FindByPredicate([&](const FU07ItemInstance& It) { return It.ItemInstanceId == Op.ItemInstanceId; });
            if (!Found) { OutErrorCode = TEXT("ERR_ITEM_NOT_FOUND"); return false; }
            const int32 MaxCap = (Op.TargetContainer == TEXT("bank")) ? U08BankMaxSlots
                : (Op.TargetContainer == TEXT("bag")) ? U08BagMaxSlots : -1;
            if (MaxCap <= 0) { OutErrorCode = TEXT("ERR_INVALID_REQUEST"); return false; }
            int32 DestSlot = Op.bHasTargetSlotIndex ? Op.TargetSlotIndex : FindFirstFreeSlot(Snap.Items, Op.TargetContainer, MaxCap);
            if (DestSlot < 0 || DestSlot >= MaxCap) { OutErrorCode = TEXT("ERR_INVENTORY_FULL"); return false; }
            const bool bOccupied = Snap.Items.ContainsByPredicate([&](const FU07ItemInstance& It) {
                return It.ItemInstanceId != Found->ItemInstanceId && It.Container == Op.TargetContainer && It.bHasSlotIndex && It.SlotIndex == DestSlot;
            });
            if (bOccupied)
            {
                DestSlot = FindFirstFreeSlot(Snap.Items, Op.TargetContainer, MaxCap);
                if (DestSlot == INDEX_NONE) { OutErrorCode = TEXT("ERR_INVENTORY_FULL"); return false; }
            }
            Found->Container = Op.TargetContainer;
            Found->SlotIndex = DestSlot;
            Found->bHasSlotIndex = true;
        }
        else if (Op.Op == TEXT("equip_item"))
        {
            FU07ItemInstance* Found = Snap.Items.FindByPredicate([&](const FU07ItemInstance& It) { return It.ItemInstanceId == Op.ItemInstanceId; });
            if (!Found) { OutErrorCode = TEXT("ERR_ITEM_NOT_FOUND"); return false; }
            const FU08ItemDefinition* Def = FU08PvECatalog::Get().FindItem(Found->ItemDefId);
            if (!Def || Def->EquipSlot < 0) { OutErrorCode = TEXT("ERR_INVALID_REQUEST"); return false; }
            if (!Def->AllowsProfession(Prof)) { OutErrorCode = TEXT("ERR_WRONG_PROFESSION"); return false; }
            const int32 DestSlot = Op.bHasTargetSlotIndex ? Op.TargetSlotIndex : Def->EquipSlot;
            if (!IsSlotValidForEquipDef(*Def, DestSlot)) { OutErrorCode = TEXT("ERR_INVALID_REQUEST"); return false; }

            FU07ItemInstance* Existing = Snap.Items.FindByPredicate([&](const FU07ItemInstance& It) {
                return It.ItemInstanceId != Found->ItemInstanceId && It.Container == TEXT("equipped") && It.bHasSlotIndex && It.SlotIndex == DestSlot;
            });
            const FString SrcContainer = Found->Container;
            const int32 SrcSlot = Found->SlotIndex;
            const bool bSrcHasSlot = Found->bHasSlotIndex;

            Found->Container = TEXT("equipped");
            Found->SlotIndex = DestSlot;
            Found->bHasSlotIndex = true;

            if (Existing)
            {
                if (SrcContainer == TEXT("bag") && bSrcHasSlot)
                {
                    Existing->Container = TEXT("bag");
                    Existing->SlotIndex = SrcSlot;
                    Existing->bHasSlotIndex = true;
                }
                else
                {
                    const int32 FreeBag = FindFirstFreeSlot(Snap.Items, TEXT("bag"), U08BagMaxSlots);
                    if (FreeBag == INDEX_NONE) { OutErrorCode = TEXT("ERR_INVENTORY_FULL"); return false; }
                    Existing->Container = TEXT("bag");
                    Existing->SlotIndex = FreeBag;
                    Existing->bHasSlotIndex = true;
                }
            }
        }
        else if (Op.Op == TEXT("claim_overflow_item"))
        {
            FU07ItemInstance* Found = Snap.Items.FindByPredicate([&](const FU07ItemInstance& It) {
                return It.ItemInstanceId == Op.ItemInstanceId && It.Container == TEXT("reward_overflow");
            });
            if (!Found) { OutErrorCode = TEXT("ERR_ITEM_NOT_FOUND"); return false; }
            const int32 FreeSlot = FindFirstFreeSlot(Snap.Items, TEXT("bag"), U08BagMaxSlots);
            if (FreeSlot == INDEX_NONE) { OutErrorCode = TEXT("ERR_INVENTORY_FULL"); return false; }
            Found->Container = TEXT("bag");
            Found->SlotIndex = FreeSlot;
            Found->bHasSlotIndex = true;
        }
        else if (Op.Op == TEXT("upgrade_skill"))
        {
            if (!IsSkillAllowedForProfession(Op.SkillCode, Prof)) { OutErrorCode = TEXT("ERR_WRONG_PROFESSION"); return false; }
            int32 CurRank = 1;
            FU07SkillRankEntry* Entry = Snap.SkillRanks.FindByPredicate([&](const FU07SkillRankEntry& E) { return E.SkillCode == Op.SkillCode; });
            if (Entry) CurRank = Entry->Rank;
            if (CurRank >= FU08PvECatalog::MaxSkillRank) { OutErrorCode = TEXT("ERR_SKILL_MAX_RANK"); return false; }
            if (Snap.SkillPointsUnspent < 1) { OutErrorCode = TEXT("ERR_INSUFFICIENT_SKILL_POINTS"); return false; }
            --Snap.SkillPointsUnspent;
            if (Entry) Entry->Rank = CurRank + 1;
            else Snap.SkillRanks.Add({ Op.SkillCode, CurRank + 1 });
        }
        else if (Op.Op == TEXT("respec_skills"))
        {
            if (bCheckSafeZoneOOC)
            {
                const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
                if (!IsInSafeZoneAndOOC(Pawn, Now, OutErrorCode)) return false;
            }
            int32 Refund = 0;
            for (const auto& E : Snap.SkillRanks)
                Refund += FMath::Max(0, E.Rank - 1);
            Snap.SkillRanks.Empty();
            Snap.SkillPointsUnspent += Refund;
        }
        else if (Op.Op == TEXT("update_respawn"))
        {
            Snap.RespawnMap = Op.RespawnMap;
            Snap.RespawnAnchorId = Op.RespawnAnchorId;
            Snap.bHasLastSafePos = true;
            Snap.LastSafePosCm = Op.LastSafePosCm;
            Snap.LastSafeYaw = Op.LastSafeYaw;
        }
    }

    ++Snap.StateVersion;
    Pawn->Progress->HydrateFromSnapshot(Snap, true, true);
    return true;
}

void UU08PvEWorldSubsystem::EmitPvEEvent(const TCHAR* EventName, const TSharedRef<FJsonObject>& Payload) const
{
    Payload->SetStringField(TEXT("event"), EventName);
    Payload->SetNumberField(TEXT("worldSeconds"), GetWorld() ? GetWorld()->GetTimeSeconds() : 0.);
    FString Out;
    FJsonSerializer::Serialize(Payload, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out));
    UE_LOG(LogU08PvE, Display, TEXT("U08_PVE_EVENT %s"), *Out);
}
