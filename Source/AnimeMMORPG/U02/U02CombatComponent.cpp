#include "U02CombatComponent.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "GameFramework/PlayerState.h"
#include "U04/U04BFPSFixture.h"
#include "U04/U04C1Profile.h"
#include "U02NetworkState.h"
#include "U03/U03Encounter.h"
#include <limits>
#include "U02CollisionWorld.h"
#include "U02VitalComponent.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "GameFramework/GameStateBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Animation/AnimInstance.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "DrawDebugHelpers.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogU02Combat, Log, All);
using namespace AnimeMMORPG::U02;

namespace
{
// Edge-only network diagnostics. No schema/state mutation; excluded from Solo
// numeric capture. Synchronous edge logs are reported as network trace overhead.
void R1DirectionTrace(AU01Character* C,const TCHAR* Event,uint64 Sequence,
    FGuid Pawn,uint64 Life,FVector2D Direction,int32 Admission=-1)
{
#if !UE_BUILD_SHIPPING
    if(!C||C->GetWorld()->GetNetMode()==NM_Standalone||!FParse::Param(FCommandLine::Get(),TEXT("U04R1InputTrace")))return;
    auto J=MakeShared<FJsonObject>();FString Source;FParse::Value(FCommandLine::Get(),TEXT("U02SourceSHA="),Source);
    J->SetStringField(TEXT("source"),Source);J->SetStringField(TEXT("event"),Event);
    J->SetStringField(TEXT("pawn"),Pawn.ToString());J->SetNumberField(TEXT("life"),double(Life));
    J->SetNumberField(TEXT("command"),double(Sequence));J->SetNumberField(TEXT("x"),Direction.X);J->SetNumberField(TEXT("y"),Direction.Y);
    J->SetNumberField(TEXT("pid"),FPlatformProcess::GetCurrentProcessId());J->SetStringField(TEXT("world"),C->GetWorld()->GetPathName());
    J->SetNumberField(TEXT("frame"),double(GFrameCounter));J->SetNumberField(TEXT("wall"),FPlatformTime::Seconds());
    J->SetNumberField(TEXT("worldTime"),C->GetWorld()->GetTimeSeconds());J->SetBoolField(TEXT("authority"),C->HasAuthority());
    J->SetNumberField(TEXT("admission"),Admission);
    FString Text;FJsonSerializer::Serialize(J,TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
    UE_LOG(LogU02Combat,Display,TEXT("U04R1_INPUT %s"),*Text);
#endif
}
class FU03NoEvents final : public AnimeMMORPG::U03::ITimelineResolver
{
public:
    TOptional<double> NextEvent(const AnimeMMORPG::U03::FTimelineModel&,double) override {return {};}
    void ResolveInterval(const AnimeMMORPG::U03::FActiveInterval&) override {}
    void ResolveEvent(AnimeMMORPG::U03::FTimelineModel&,double) override {checkNoEntry();}
};
}
UU02CombatComponent::UU02CombatComponent()
{
    PrimaryComponentTick.bCanEverTick=true;PrimaryComponentTick.TickGroup=TG_PrePhysics;SetIsReplicatedByDefault(true);
}
AU01Character* UU02CombatComponent::Character() const {return Cast<AU01Character>(GetOwner());}
void UU02CombatComponent::BeginPlay()
{
    Super::BeginPlay();auto* C=Character();
    if(!C||!GetWorld()||(GetWorld()->WorldType!=EWorldType::Game&&GetWorld()->WorldType!=EWorldType::PIE)){SetComponentTickEnabled(false);return;}
    C->GetU01Movement()->AddTickPrerequisiteComponent(this);
    TArray<UPrimitiveComponent*> Parts;C->GetComponents(Parts);for(auto* P:Parts)P->SetCollisionResponseToChannel(ECC_GameTraceChannel2,ECR_Ignore);
    if(C->GetMesh()->GetSkeletalMeshAsset())if(auto* Class=LoadClass<UAnimInstance>(nullptr,TEXT("/Game/AnimeMMORPG/U03/Animation/ABP_U03.ABP_U03_C")))C->GetMesh()->SetAnimInstanceClass(Class);
    if(C->HasAuthority())
    {
        Model=MakeUnique<AnimeMMORPG::U03::FTimelineModel>(FLifeId{C->NetworkPawnId,1},GetWorld()->GetTimeSeconds());
        if(!C->IsA<AU03Monster>())
        {
            AnimeMMORPG::U06::RegisterKiemVuCatalog(Model->Registry());
            AnimeMMORPG::U06::RegisterCoXaCatalog(Model->Registry());
            const auto DefaultSlots=AnimeMMORPG::U06::DefaultKiemVuSlots(AnimeMMORPG::U06::ESpecTag::Base);
            for(int32 I=0;I<AnimeMMORPG::U06::FLoadoutState::SlotCount&&I<DefaultSlots.Num();++I)
                Model->Loadout().Slots[I]=DefaultSlots[I];
        }
        Publish(Model->Time(),true);GetWorld()->GetSubsystem<UU02CollisionWorld>()->RegisterCombat(this);
    }
}
void UU02CombatComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if(GetWorld())if(auto* W=GetWorld()->GetSubsystem<UU02CollisionWorld>())W->UnregisterCombat(this);
    OnActiveInterval.Clear();BeforeActionMutation.Unbind();OnBuildSwitchCommitted.Clear();OnRuleSetChanged.Clear();Super::EndPlay(Reason);
}
void UU02CombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(UU02CombatComponent,Snapshot);DOREPLIFETIME(UU02CombatComponent,RepLoadout);DOREPLIFETIME(UU02CombatComponent,RepResource);DOREPLIFETIME_CONDITION(UU02CombatComponent,OwnerAdmission,COND_OwnerOnly);}
void UU02CombatComponent::SubmitAttackIntent(uint64 Sequence,double Local,double Yaw)
{SubmitCombatIntent(AnimeMMORPG::U03::ECommand::Attack,Sequence,Local,Yaw);}
void UU02CombatComponent::SubmitAttackWithPitchIntent(uint64 Sequence,double Local,double Yaw,double Pitch,FVector2D Direction)
{
    if(!Character())return;
    if(Character()->HasAuthority())ReceiveIntent(AnimeMMORPG::U03::ECommand::Attack,Sequence,Local,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Direction,Pitch,0xFF);
    else {LastSentCommand=Sequence;LastSentLife=Snapshot.LifeGeneration;ServerSkillCombat(uint8(AnimeMMORPG::U03::ECommand::Attack),0xFF,Sequence,Local,Yaw,Pitch,Snapshot.PawnId,Snapshot.LifeGeneration,Direction);}
}
void UU02CombatComponent::SubmitCombatIntent(AnimeMMORPG::U03::ECommand Command,uint64 Sequence,double Local,double Yaw,FVector2D Direction)
{
    if(!Character())return;
    if(Command==AnimeMMORPG::U03::ECommand::Dodge)R1DirectionTrace(Character(),TEXT("Sent"),Sequence,Snapshot.PawnId,Snapshot.LifeGeneration,Direction);
    if(Character()->HasAuthority())ReceiveIntent(Command,Sequence,Local,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Direction);
    else {LastSentCommand=Sequence;LastSentLife=Snapshot.LifeGeneration;ServerCombat(uint8(Command),Sequence,Local,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Direction);}
}
void UU02CombatComponent::SubmitSkillSlotIntent(uint8 Slot,uint64 Sequence,double Local,double Yaw,double Pitch,FVector2D Direction)
{
    if(!Character())return;
    if(Character()->HasAuthority())ReceiveIntent(AnimeMMORPG::U03::ECommand::SkillSlot,Sequence,Local,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Direction,Pitch,Slot);
    else {LastSentCommand=Sequence;LastSentLife=Snapshot.LifeGeneration;ServerSkillCombat(uint8(AnimeMMORPG::U03::ECommand::SkillSlot),Slot,Sequence,Local,Yaw,Pitch,Snapshot.PawnId,Snapshot.LifeGeneration,Direction);}
}
void UU02CombatComponent::SubmitReloadIntent(uint64 Sequence,double Local,double Yaw)
{
    if(!Character())return;
    if(Character()->HasAuthority())ReceiveIntent(AnimeMMORPG::U03::ECommand::Reload,Sequence,Local,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration);
    else {LastSentCommand=Sequence;LastSentLife=Snapshot.LifeGeneration;ServerSkillCombat(uint8(AnimeMMORPG::U03::ECommand::Reload),0xFF,Sequence,Local,Yaw,0.,Snapshot.PawnId,Snapshot.LifeGeneration,FVector2D::ZeroVector);}
}
void UU02CombatComponent::SubmitAimIntent(bool bPressed,uint64 Sequence,double Local,double Yaw)
{
    if(!Character())return;
    const auto Cmd=bPressed?AnimeMMORPG::U03::ECommand::AimPress:AnimeMMORPG::U03::ECommand::AimRelease;
    if(Character()->HasAuthority())ReceiveIntent(Cmd,Sequence,Local,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration);
    else {LastSentCommand=Sequence;LastSentLife=Snapshot.LifeGeneration;ServerSkillCombat(uint8(Cmd),0xFF,Sequence,Local,Yaw,0.,Snapshot.PawnId,Snapshot.LifeGeneration,FVector2D::ZeroVector);}
}
bool UU02CombatComponent::RegisterSkillDefinition(const AnimeMMORPG::U06::FSkillDefinition& Def)
{
    if(!Model||!Character()||!Character()->HasAuthority()||!Def.IsValid())return false;
    Model->Registry().Register(Def);return true;
}
void UU02CombatComponent::SetSafeZoneAuthority(bool bInSafeZone)
{
    if(!Model||!Character()||!Character()->HasAuthority())return;
    if(Model->Loadout().bInSafeZone==bInSafeZone)return;
    Model->Loadout().bInSafeZone=bInSafeZone;
    Publish(FMath::Max(Model->Time(),double(GetWorld()->GetTimeSeconds())),true);
}
void UU02CombatComponent::SetInActiveMatchAuthority(bool bInMatch)
{
    if(!Model||!Character()||!Character()->HasAuthority())return;
    if(Model->Loadout().bInActiveMatch==bInMatch)return;
    Model->Loadout().bInActiveMatch=bInMatch;
    Publish(FMath::Max(Model->Time(),double(GetWorld()->GetTimeSeconds())),true);
}
void UU02CombatComponent::ClearCombatTimerForStaging()
{
    if(!Model||!Character()||!Character()->HasAuthority())return;
    Model->Loadout().LastHostileSeconds=-1000.;
    Publish(FMath::Max(Model->Time(),double(GetWorld()->GetTimeSeconds())),true);
}
void UU02CombatComponent::SetRuleSetAuthority(AnimeMMORPG::U06::ERuleSet InRuleSet)
{
    if(!Model||!Character()||!Character()->HasAuthority())return;
    Model->Loadout().RuleSet=InRuleSet;
    Publish(FMath::Max(Model->Time(),double(GetWorld()->GetTimeSeconds())),true);
    OnRuleSetChanged.Broadcast(InRuleSet);
}
void UU02CombatComponent::SetSkillRanksAuthority(const TMap<uint32, int32>& InRanks)
{
    if(!Model||!Character()||!Character()->HasAuthority())return;
    Model->SetSkillRanks(InRanks);
}
int32 UU02CombatComponent::GetEffectiveSkillRank(uint32 SkillCode) const
{
    return Model ? Model->GetEffectiveSkillRank(SkillCode) : 1;
}
bool UU02CombatComponent::ApplyBuildSwitchClean(AnimeMMORPG::U06::EProfession NewProf,AnimeMMORPG::U06::ESpecTag NewSpec,const TArray<AnimeMMORPG::U06::FSkillId>& NewSlots,double Now,FString& OutReason)
{
    if(!Model||!Character()||!Character()->HasAuthority())
    {OutReason=TEXT("Chỉ máy chủ mới có quyền đổi nghề/bộ kỹ năng.");return false;}
    auto* W=GetWorld()->GetSubsystem<UU02CollisionWorld>();
    if(W)W->DrainAt(Now);
    const bool bClassChanged=Model->Loadout().Profession!=NewProf;
    if(!Model->SwitchBuildClean(NewProf,NewSpec,NewSlots,Now,OutReason))return false;
    QueuedIntents.Empty();QueuedAim.Empty();
    if(Character()->Vital)Character()->Vital->ClearShieldsForBuildSwitch(Now);
    if(W)W->RevokeAllForBuildSwitch(Model->GetLife().Pawn,Now);
    if(bClassChanged&&W)
    {
        auto NextLife=Model->GetLife();++NextLife.Generation;
        W->MarkDead(Model->GetLife());
        Model->ResetLife(NextLife,Now);
        if(Character()->Vital)Character()->Vital->ResetLabCombat(NextLife.Generation);
        W->RebaseResetSubject(Character());
    }
    Snapshot.ActionSequence=0;Snapshot.Phase=uint8(EPhase::Idle);Snapshot.bLocked=false;
    RepLoadout.LastNotice=OutReason;
    Publish(Now,true);
    return true;
}
bool UU02CombatComponent::ApplyTemporaryPvPPrepBuild(AnimeMMORPG::U06::EProfession SameProf, AnimeMMORPG::U06::ESpecTag NewSpec, const TArray<uint32>& SlotCodes, double Now, FString& OutReason)
{
    if (!Model || !Character() || !Character()->HasAuthority())
    {
        OutReason = TEXT("Chỉ máy chủ mới có quyền đổi build chuẩn bị PvP.");
        return false;
    }
    if (SameProf != Model->Loadout().Profession)
    {
        OutReason = TEXT("Không thể đổi sang nghề khác trong pha chuẩn bị đấu trường PvP.");
        return false;
    }
    TArray<AnimeMMORPG::U06::FSkillId> NewSlots;
    NewSlots.Reserve(SlotCodes.Num());
    for (uint32 Code : SlotCodes)
    {
        if (const auto* Def = Model->Registry().FindByCode(Code)) NewSlots.Add(Def->Id);
        else NewSlots.Add(AnimeMMORPG::U06::FSkillId{});
    }
    // Temporary Arena-only switch: do NOT broadcast OnBuildSwitchCommitted so SQLite PvE build stays untouched (U09-Q4).
    return ApplyBuildSwitchClean(SameProf, NewSpec, NewSlots, Now, OutReason);
}
bool UU02CombatComponent::ScrubAllEffectsAndResetForPvP(double Now)
{
    if (!Model || !Character() || !Character()->HasAuthority()) return false;
    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
    {
        W->DrainAt(Now);
        W->RevokeAllForBuildSwitch(Model->GetLife().Pawn, Now);
    }
    Model->Effects().ClearAll();
    QueuedIntents.Empty();
    QueuedAim.Empty();
    if (Character()->Vital)
    {
        Character()->Vital->ClearShieldsForBuildSwitch(Now);
    }
    const bool bReset = ResetEncounterCombat(Now);
    Character()->GetU01Movement()->ResetEncounterMotor();
    ClearCombatTimerForStaging();
    Publish(Now, true);
    return bReset;
}
bool UU02CombatComponent::HydrateLoadoutFromPersistence(AnimeMMORPG::U06::EProfession NewProf, AnimeMMORPG::U06::ESpecTag NewSpec, const TArray<uint32>& SlotCodes, uint64 PersistedRevision, double Now, FString& OutReason)
{
    if (!Model || !Character() || !Character()->HasAuthority())
    {
        OutReason = TEXT("Chỉ máy chủ mới có quyền nạp bộ kỹ năng từ lưu trữ.");
        return false;
    }
    TArray<AnimeMMORPG::U06::FSkillId> NewSlots;
    NewSlots.Reserve(SlotCodes.Num());
    for (uint32 Code : SlotCodes)
    {
        if (const auto* Def = Model->Registry().FindByCode(Code)) NewSlots.Add(Def->Id);
        else NewSlots.Add(AnimeMMORPG::U06::FSkillId{});
    }
    auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>();
    if (W) W->DrainAt(Now);
    if (!Model->HydrateLoadoutFromPersistence(NewProf, NewSpec, NewSlots, PersistedRevision, Now, OutReason))
        return false;
    QueuedIntents.Empty(); QueuedAim.Empty();
    if (Character()->Vital) Character()->Vital->ClearShieldsForBuildSwitch(Now);
    if (W) W->RevokeAllForBuildSwitch(Model->GetLife().Pawn, Now);
    Snapshot.ActionSequence = 0; Snapshot.Phase = uint8(EPhase::Idle); Snapshot.bLocked = false;
    RepLoadout.LastNotice = TEXT("OK");
    Publish(Now, true);
    return true;
}
void UU02CombatComponent::RequestBuildSwitch(AnimeMMORPG::U06::EProfession NewProf,AnimeMMORPG::U06::ESpecTag NewSpec,const TArray<uint32>& SlotCodes)
{
    if(!Character())return;
    if(Character()->HasAuthority())ServerRequestBuildSwitch_Implementation(uint8(NewProf),uint8(NewSpec),SlotCodes);
    else ServerRequestBuildSwitch(uint8(NewProf),uint8(NewSpec),SlotCodes);
}
void UU02CombatComponent::ServerRequestBuildSwitch_Implementation(uint8 NewProf,uint8 NewSpec,const TArray<uint32>& SlotCodes)
{
    if(!Model||!Character()||!Character()->HasAuthority())return;
    TArray<AnimeMMORPG::U06::FSkillId> NewSlots;
    NewSlots.Reserve(SlotCodes.Num());
    for(uint32 Code:SlotCodes)
    {
        if(const auto* Def=Model->Registry().FindByCode(Code)) NewSlots.Add(Def->Id);
        else NewSlots.Add(AnimeMMORPG::U06::FSkillId{});
    }
    FString Notice;
    const auto TargetProf = static_cast<AnimeMMORPG::U06::EProfession>(NewProf);
    const auto TargetSpec = static_cast<AnimeMMORPG::U06::ESpecTag>(NewSpec);
    const bool Ok=ApplyBuildSwitchClean(TargetProf,TargetSpec,NewSlots,GetWorld()->GetTimeSeconds(),Notice);
    RepLoadout.LastNotice=Ok?TEXT("OK"):Notice;
    Character()->ForceNetUpdate();
    if(Ok)
    {
        TArray<uint32> CommittedCodes;
        CommittedCodes.Reserve(AnimeMMORPG::U06::FLoadoutState::SlotCount);
        for(int32 I=0;I<AnimeMMORPG::U06::FLoadoutState::SlotCount;++I)
            CommittedCodes.Add(Model->Loadout().Slots[I].Code);
        OnBuildSwitchCommitted.Broadcast(TargetProf,TargetSpec,CommittedCodes);
    }
}
void UU02CombatComponent::ServerAttack_Implementation(uint64 Sequence,double Local,double Yaw,FGuid Pawn,uint64 Life)
{ReceiveIntent(AnimeMMORPG::U03::ECommand::Attack,Sequence,Local,Yaw,Pawn,Life);}
void UU02CombatComponent::ServerCombat_Implementation(uint8 Command,uint64 Sequence,double Local,double Yaw,FGuid Pawn,uint64 Life,FVector2D Direction)
{ReceiveIntent(static_cast<AnimeMMORPG::U03::ECommand>(Command),Sequence,Local,Yaw,Pawn,Life,Direction);}
void UU02CombatComponent::ServerSkillCombat_Implementation(uint8 Command,uint8 Slot,uint64 Sequence,double Local,double Yaw,double Pitch,FGuid Pawn,uint64 Life,FVector2D Direction)
{ReceiveIntent(static_cast<AnimeMMORPG::U03::ECommand>(Command),Sequence,Local,Yaw,Pawn,Life,Direction,Pitch,Slot);}
void UU02CombatComponent::ReceiveIntent(AnimeMMORPG::U03::ECommand Command,uint64 Sequence,double Local,double Yaw,FGuid Pawn,uint64 Life,FVector2D Direction,double Pitch,uint8 Slot)
{
    if(!Model||!Character()||!Character()->HasAuthority())return;
    if(QueuedIntents.Num()>=64){++RejectedCount;return;}
    QueuedIntents.Add({{Sequence,{Pawn,Life},Command,0,Yaw,Direction,Pitch,Slot},Local,GetWorld()->GetTimeSeconds()});
    if(Command==AnimeMMORPG::U03::ECommand::Dodge)R1DirectionTrace(Character(),TEXT("Received"),Sequence,Pawn,Life,Direction);
    if(U04B::Enabled(GetWorld()))
    {auto J=GetDiagnostics();J->SetNumberField(TEXT("command"),double(Sequence));J->SetNumberField(TEXT("commandType"),uint8(Command));J->SetNumberField(TEXT("localInput"),Local);J->SetNumberField(TEXT("receive"),GetWorld()->GetTimeSeconds());J->SetStringField(TEXT("receivedPosition"),Character()->GetActorLocation().ToString());if(U04B::InputDiagnosticEnabled(GetWorld())){J->SetNumberField(TEXT("intentX"),Direction.X);J->SetNumberField(TEXT("intentY"),Direction.Y);J->SetNumberField(TEXT("intentYaw"),Yaw);J->SetStringField(TEXT("receiveVelocity"),Character()->GetVelocity().ToString());}U04B::Event(GetWorld(),TEXT("Received"),J);}
}
void UU02CombatComponent::SetControlPlaying(bool Playing)
{
    if(!Character())return;
    if(Character()->HasAuthority())ServerControlPlaying_Implementation(Playing,Snapshot.PawnId,Snapshot.LifeGeneration);else ServerControlPlaying(Playing,Snapshot.PawnId,Snapshot.LifeGeneration);
}
void UU02CombatComponent::ServerControlPlaying_Implementation(bool Playing,FGuid Pawn,uint64 Life)
{
    if(!Model||Model->GetLife().Pawn!=Pawn||Model->GetLife().Generation!=Life)return;
    bAuthorityPlaying=Playing;
    if(auto* E=AU03Encounter::ForSubject(Character()))if(E->GetSnapshot().Player==Character())Character()->GetU01Movement()->ApplyEncounterControlAuthority(!Playing);
    if(!Playing)DiscardPendingInputs();
}
void UU02CombatComponent::DiscardInputsForCompressedControl(bool bMaskUnchanged)
{
    const auto* Pawn = Character();
    if (!Pawn || !Pawn->HasAuthority() || !Model || !Pawn->Vital || !(Pawn->Vital->GetLife() == Model->GetLife()))
    {
        LastCompressedControlDiscardLife.Reset();
        DiscardPendingInputs();
        return;
    }
    const auto Life = Model->GetLife();
    if (bMaskUnchanged && LastCompressedControlDiscardLife.IsSet() && *LastCompressedControlDiscardLife == Life &&
        QueuedIntents.IsEmpty() && QueuedAim.IsEmpty() && !Model->GetPending().IsSet() &&
        !Model->GetPendingDodge().IsSet() && !Model->Defense().bGuard && !Model->Defense().bGuardHeld)
        return;
    DiscardPendingInputs();
    LastCompressedControlDiscardLife = Life;
}

void UU02CombatComponent::DiscardPendingInputs()
{
    if(!Model)return;
    if(BeforeActionMutation.IsBound())BeforeActionMutation.Execute(GetWorld()->GetTimeSeconds());
    for(const auto& E:QueuedIntents)if(E.Intent.Life==Model->GetLife())AdmissionWatermark=FMath::Max(AdmissionWatermark,E.Intent.Sequence);
    QueuedIntents.Empty();Model->DropGuardCurrent();Publish(Model->Time(),true);
}
void UU02CombatComponent::ServerAim_Implementation(double Yaw,FGuid Pawn,uint64 Life,uint64 Action)
{if(Model&&FMath::IsFinite(Yaw)&&QueuedAim.Num()<16)QueuedAim.Add({Yaw,Pawn,Life,Action});}
void UU02CombatComponent::ServerGuardAim_Implementation(double Yaw,FGuid Pawn,uint64 Life,uint64 Guard)
{if(Model&&Guard&&FMath::IsFinite(Yaw)&&QueuedAim.Num()<16)QueuedAim.Add({Yaw,Pawn,Life,0,Guard});}
void UU02CombatComponent::HandleAttack(uint64 Sequence,double Local,double Yaw,double Now)
{
    // Native test adapter uses the identical enqueue + world barrier path.
    ReceiveIntent(AnimeMMORPG::U03::ECommand::Attack,Sequence,Local,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration);
    if(auto* W=GetWorld()->GetSubsystem<UU02CollisionWorld>())W->DrainAt(Now);
}
void UU02CombatComponent::ProcessQueuedIntents(double Now)
{
    using namespace AnimeMMORPG::U03;
    if(!Model)return;
    for(const auto& A:QueuedAim)if(A.Pawn==Snapshot.PawnId&&A.Life==Snapshot.LifeGeneration&&
        (A.Guard?(Model->Defense().bGuard&&A.Guard==Model->Defense().GuardSequence):(!Model->Defense().bGuard&&A.Action==Snapshot.ActionSequence)))
        if(Model->UpdateAim(Now,A.Yaw)){StartupTurn.Retarget(Now,A.Yaw);Publish(Now,true);}
    QueuedAim.Empty();
    auto* C=Character();auto* M=C->GetU01Movement();FAdmissionContext Context;
    Context.bPlaying=bAuthorityPlaying&&!(M->GetLockMask()&(uint8(EU01MotorLock::Control)|uint8(EU01MotorLock::Interacting)));
    if(const auto* PC=Cast<AU01PlayerController>(C->GetController()))Context.bPlaying&=PC->ControlState==EU01ControlState::Playing;
    Context.bGrounded=M->IsMovingOnGround();Context.bDead=C->Vital&&C->Vital->GetSnapshot().bDead;
    Context.bMonster=C->IsA<AU03Monster>();Context.bDodgeEnabled=!Context.bMonster;Context.bDefenseEnabled=!Context.bMonster;
    auto Commands=MoveTemp(QueuedIntents);QueuedIntents.Empty();
    Commands.Sort([](const auto& A,const auto& B){return A.Receive!=B.Receive?A.Receive<B.Receive:A.Intent.Sequence<B.Intent.Sequence;});
    TSet<uint64> Conflicts;
    for(int32 A=0;A<Commands.Num();++A)for(int32 B=A+1;B<Commands.Num();++B)
        if(Commands[A].Intent.Sequence==Commands[B].Intent.Sequence && (Commands[A].Intent.Command!=Commands[B].Intent.Command||Commands[A].Intent.AimYaw!=Commands[B].Intent.AimYaw||Commands[A].Intent.Direction!=Commands[B].Intent.Direction||!(Commands[A].Intent.Life==Commands[B].Intent.Life)))Conflicts.Add(Commands[A].Intent.Sequence);
    TArray<TArray<FCombatIntent>> Admissible;
    TArray<double> ReceiveGroups;
    for(auto& Entry:Commands)
    {
        auto& I=Entry.Intent;I.Receive=Now;LastCommand=FMath::Max(LastCommand,I.Sequence);
        EAdmission Result=EAdmission::Invalid;
        if(I.Life==Model->GetLife())
        {
            if(Conflicts.Contains(I.Sequence)){Result=EAdmission::Invalid;AdmissionWatermark=FMath::Max(AdmissionWatermark,I.Sequence);}
            else if(I.Sequence==0||I.Sequence<=AdmissionWatermark)Result=EAdmission::Stale;
            else
            {
                AdmissionWatermark=I.Sequence;
                if((Context.bMonster&&I.Command==ECommand::Monster)||I.Command==ECommand::Q||I.Command==ECommand::E||I.Command==ECommand::Attack||I.Command==ECommand::Dodge||I.Command==ECommand::Guard||I.Command==ECommand::GuardRelease||I.Command==ECommand::Escape||I.Command==ECommand::SkillSlot||I.Command==ECommand::Reload||I.Command==ECommand::AimPress||I.Command==ECommand::AimRelease)
                {
                    int32 Group=ReceiveGroups.Find(Entry.Receive);
                    if(Group==INDEX_NONE){Group=ReceiveGroups.Add(Entry.Receive);Admissible.AddDefaulted();}
                    Admissible[Group].Add(I);continue;
                }
                else Result=EAdmission::Unsupported;
            }
        }
        OwnerAdmission.Command=I.Sequence;OwnerAdmission.Admission=uint8(Result);++OwnerAdmission.Revision;
        const bool Success=Result==EAdmission::Accepted||Result==EAdmission::Queued||Result==EAdmission::Replaced;
        if(Success){++AcceptedCount;if(Result==EAdmission::Queued)++QueuedCount;if(Result==EAdmission::Replaced)++ReplacedCount;LastReject=EReject::None;}
        else {++RejectedCount;LastReject=Result==EAdmission::Stale||!(I.Life==Model->GetLife())?EReject::StaleCommand:!Context.bPlaying?EReject::NotPlaying:!Context.bGrounded?EReject::Airborne:Context.bDead?EReject::Defeated:!FMath::IsFinite(I.AimYaw)?EReject::InvalidAim:EReject::Busy;}
        Publish(Now,true);
        Trace(Success?TEXT("Admitted"):TEXT("Rejected"),Now,FString::Printf(TEXT("command=%llu admission=%u localInput=%.17g receive=%.17g accept=%.17g"),I.Sequence,uint8(Result),Entry.LocalSeconds,Entry.Receive,Now));
    }
    const uint64 BeforeDodge=Model->Dodge().Sequence;
    const uint64 BeforeFeint=Model->Feint().Sequence;
    const FVector U04AdmissionVelocity=C->GetVelocity(); // output-only observation before SubmitBatch
    FU03NoEvents ResolvedBarrier;TArray<FAdmissionResult> Results;
    for(auto& Group:Admissible)Results.Append(Model->SubmitBatch(MoveTemp(Group),Context,ResolvedBarrier));
    if(C&&C->Vital)
    {
        for(const auto& E:Model->ConsumePendingCastSelfEffects())
        {
            if(E.Kind==AnimeMMORPG::U06::EEffectKind::Heal)C->Vital->ApplyHeal(FMath::RoundToInt(E.Magnitude),Now);
            else if(E.Kind==AnimeMMORPG::U06::EEffectKind::Shield&&E.DurationSeconds>0.)
                C->Vital->AddSkillShield(E.SourceKey?E.SourceKey:1001ull,FMath::RoundToInt(E.Magnitude),Now+E.DurationSeconds,Now);
        }
    }
    if((BeforeFeint!=Model->Feint().Sequence||BeforeDodge!=Model->Dodge().Sequence||(!Model->Current()&&Model->Defense().bGuard)) && Snapshot.ActionSequence)
    {Snapshot.Phase=uint8(EPhase::Cancelled);Snapshot.ServerSeconds=Now;GetWorld()->GetSubsystem<UU02CollisionWorld>()->ObserveCombat(this);}
    for(const auto& R:Results)
    {
        if(GetWorld()->GetNetMode()!=NM_Standalone&&FParse::Param(FCommandLine::Get(),TEXT("U04R1InputTrace"))&&Commands.ContainsByPredicate([&](const auto& Entry){return Entry.Intent.Sequence==R.Sequence&&Entry.Intent.Command==ECommand::Dodge;}))R1DirectionTrace(C,TEXT("AuthorityAdmission"),R.Sequence,Model->GetLife().Pawn,Model->GetLife().Generation,FVector2D(Model->Dodge().Direction.X,Model->Dodge().Direction.Y),uint8(R.Result));
        OwnerAdmission.Command=R.Sequence;OwnerAdmission.Admission=uint8(R.Result);++OwnerAdmission.Revision;
        const bool Success=R.Result==EAdmission::Accepted||R.Result==EAdmission::Queued||R.Result==EAdmission::Replaced;
        if(Success){++AcceptedCount;if(R.Result==EAdmission::Queued)++QueuedCount;if(R.Result==EAdmission::Replaced)++ReplacedCount;LastReject=EReject::None;}
        else {++RejectedCount;LastReject=R.Result==EAdmission::Stale?EReject::StaleCommand:!Context.bPlaying?EReject::NotPlaying:!Context.bGrounded?EReject::Airborne:Context.bDead?EReject::Defeated:EReject::Busy;}
        if(U04B::InputDiagnosticEnabled(GetWorld())){auto J=GetDiagnostics();J->SetNumberField(TEXT("command"),double(R.Sequence));J->SetNumberField(TEXT("admissionResult"),uint8(R.Result));J->SetNumberField(TEXT("at"),Now);J->SetStringField(TEXT("velocityBeforeBatch"),U04AdmissionVelocity.ToString());J->SetStringField(TEXT("velocityAfterBatch"),C->GetVelocity().ToString());J->SetStringField(TEXT("modelDirection"),Model->Dodge().Direction.ToString());J->SetNumberField(TEXT("modelDodgeStart"),Model->Dodge().Start);U04B::Event(GetWorld(),TEXT("AuthorityAdmission"),J);}
        Trace(Success?TEXT("Admitted"):TEXT("Rejected"),Now,FString::Printf(TEXT("command=%llu admission=%u accept=%.17g"),R.Sequence,uint8(R.Result),Now));
    }
    Publish(Now);
}
void UU02CombatComponent::RememberCurrent(double Now)
{
    if(!Model||!Model->Current())return;
    const auto& A=*Model->Current();const auto& D=A.GetDefinition();
    if(Snapshot.ActionSequence!=A.Identity.Sequence||Snapshot.LifeGeneration!=A.Identity.Source.Generation)
    {
        StartupTurn.Begin(Character()->GetActorRotation().Yaw,A.Yaw,A.Start,A.Start+D.ActiveStart);
        Snapshot.ActionSequence=A.Identity.Sequence;Snapshot.StartSeconds=A.Start;
    }
    Snapshot.DefinitionId=uint8(D.Id);Snapshot.DefinitionVersion=D.Version;Snapshot.RawDamage=D.RawDamage;
    Snapshot.ActiveStart=D.ActiveStart;Snapshot.ActiveEnd=D.ActiveEnd;Snapshot.Duration=D.Duration;
    Snapshot.AimYawDegrees=A.Yaw;
}
bool UU02CombatComponent::AdvanceAuthority(double Now,bool)
{if(!Model)return false;GetWorld()->GetSubsystem<UU02CollisionWorld>()->DrainAt(Now);return Model->Time()==Now;}
bool UU02CombatComponent::CancelAt(ECancel Reason,double Now)
{
    if(!Model)return false;
    if(Reason==ECancel::Menu||Reason==ECancel::Focus){DiscardPendingInputs();return false;}
    // Dodge/guard gameplay is not available until B1/B2.
    if(Reason==ECancel::Dodge||Reason==ECancel::Guard)return false;
    const auto Cut=Reason==ECancel::LostGround?AnimeMMORPG::U03::ECutoff::LostGround:AnimeMMORPG::U03::ECutoff::Death;
    return GetWorld()->GetSubsystem<UU02CollisionWorld>()->ApplyLifecycle(this,Now,Cut,false);
}
bool UU02CombatComponent::CancelAction(ECancel Reason){return CancelAt(Reason,GetWorld()->GetTimeSeconds());}
void UU02CombatComponent::HandleDefeat(double At)
{
    if(!Model||!Character()->HasAuthority())return;
    GetWorld()->GetSubsystem<UU02CollisionWorld>()->ApplyLifecycle(this,At,AnimeMMORPG::U03::ECutoff::Death,false);
    Character()->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated,true);Trace(TEXT("VitalDeath"),At);
}
void UU02CombatComponent::LostGround()
{if(Model)GetWorld()->GetSubsystem<UU02CollisionWorld>()->ApplyLifecycle(this,GetWorld()->GetTimeSeconds(),AnimeMMORPG::U03::ECutoff::LostGround,false);}
void UU02CombatComponent::Landed()
{if(Model)GetWorld()->GetSubsystem<UU02CollisionWorld>()->ApplyLifecycle(this,GetWorld()->GetTimeSeconds(),AnimeMMORPG::U03::ECutoff::LostGround,true);}
bool UU02CombatComponent::ResetLabCombat()
{
    if(AU03Encounter::ForSubject(GetOwner()))return false;
#if UE_BUILD_SHIPPING
    return false;
#else
    if(!Model||!Character()->HasAuthority())return false;
    const double Now=FMath::Max(double(GetWorld()->GetTimeSeconds()),Model->Time());auto* W=GetWorld()->GetSubsystem<UU02CollisionWorld>();W->DrainAt(Now);
    return ResetEncounterCombat(Now);
#endif
}
void UU02CombatComponent::SubmitMonsterIntent(uint64 Sequence,double At,double Yaw)
{
    if(!Character()||!Character()->HasAuthority()||!Character()->IsA<AU03Monster>())return;
    ReceiveIntent(AnimeMMORPG::U03::ECommand::Monster,Sequence,At,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration);
    ProcessQueuedIntents(At);
}
void UU02CombatComponent::ConfigureMonsterSkillsAuthority(const TArray<AnimeMMORPG::U06::FSkillDefinition>& Defs, uint8 ImmuneHardCCMask)
{
    if(!Model||!Character()||!Character()->HasAuthority()||!Character()->IsA<AU03Monster>())return;
    Model->RegisterMonsterLoadout(Defs);
    Model->SetImmuneHardCCMask(ImmuneHardCCMask);
    Publish(Model->Time(),true);
}
void UU02CombatComponent::SubmitMonsterSkillIntent(uint8 Slot, uint64 Sequence, double At, double Yaw, double Pitch)
{
    if(!Character()||!Character()->HasAuthority()||!Character()->IsA<AU03Monster>())return;
    ReceiveIntent(AnimeMMORPG::U03::ECommand::Monster,Sequence,At,Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,FVector2D::ZeroVector,Pitch,Slot);
    ProcessQueuedIntents(At);
}
bool UU02CombatComponent::IsMonsterSkillReady(uint8 Slot, double Now) const
{
    if(!Model)return false;
    const auto SlotId=Model->Loadout().GetSlot(Slot);
    const auto* RawDef=SlotId.IsValid()?Model->Registry().FindByCode(SlotId.Code):nullptr;
    if(!RawDef||!RawDef->IsValid())return false;
    return Model->SkillCooldowns().IsReady(*RawDef,Now);
}
bool UU02CombatComponent::ResetEncounterCombat(double Now)
{
    if(!Model||!Character()->HasAuthority()||Now<Model->Time())return false;
    auto* W=GetWorld()->GetSubsystem<UU02CollisionWorld>();W->MarkDead(Model->GetLife());
    for(const auto& I:QueuedIntents)if(I.Intent.Life==Model->GetLife()){AdmissionWatermark=FMath::Max(AdmissionWatermark,I.Intent.Sequence);LastCommand=FMath::Max(LastCommand,I.Intent.Sequence);}
    auto Life=Model->GetLife();++Life.Generation;if(!Model->ResetLife(Life,Now))return false;
    QueuedIntents.Empty();QueuedAim.Empty();Snapshot.ActionSequence=0;Snapshot.Phase=uint8(EPhase::Idle);Snapshot.bLocked=false;Snapshot.DefenseEvent=0;Snapshot.DefenseResult=0;Snapshot.DefenseEventTime=0;Snapshot.ParryFeedbackSequence=0;Snapshot.ParryFeedbackTime=0;Snapshot.FeintLockEnd=0;Snapshot.FeintLastSuccess=-1;Snapshot.FeintSequence=0;Snapshot.FeintAction=0;Snapshot.InterruptSequence=0;Snapshot.InterruptedAction=0;Snapshot.InterruptTime=0;
    OwnerAdmission.PendingCommand=0;OwnerAdmission.PendingExpires=0;
    if(Character()->Vital)Character()->Vital->ResetLabCombat(Life.Generation);
    Publish(Now,true);W->RebaseResetSubject(Character());Trace(TEXT("Reset"),Now);return true;
}
void UU02CombatComponent::Publish(double Now,bool Force)
{
    if(!Model)return;const auto Before=Snapshot;const auto BeforeRes=RepResource;const auto BeforeLoad=RepLoadout;RememberCurrent(Now);const auto Life=Model->GetLife();
    Snapshot.PawnId=Life.Pawn;Snapshot.LifeGeneration=Life.Generation;Snapshot.ServerSeconds=Now;
    if(Before.DodgeSequence!=Model->Dodge().Sequence && Snapshot.ActionSequence && !Model->Current())
    {Snapshot.Phase=uint8(EPhase::Cancelled);GetWorld()->GetSubsystem<UU02CollisionWorld>()->ObserveCombat(this);}
    if(const auto* A=Model->Current())
    {
        Snapshot.Phase=uint8(Now>=A->Cutoff?EPhase::Cancelled:Now<A->Start+Snapshot.ActiveStart?EPhase::Startup:Now<A->Start+Snapshot.ActiveEnd?EPhase::Active:EPhase::Recovery);
        Snapshot.bLocked=Now<A->Cutoff&&Now<A->End();Snapshot.bYawLocked=Snapshot.bLocked&&Now>=A->Start+Snapshot.ActiveStart;
    }
    else {Snapshot.bLocked=false;Snapshot.bYawLocked=false;if(Snapshot.ActionSequence&&Snapshot.Phase!=uint8(EPhase::Cancelled))Snapshot.Phase=uint8(EPhase::Finished);}
    const auto& D=Model->Dodge();if(Snapshot.DodgeSequence!=D.Sequence)Snapshot.DodgeOrigin=Character()->GetActorLocation();Snapshot.DodgeSequence=D.Sequence;Snapshot.DodgeCharges=D.Charges;Snapshot.DodgeStart=D.Start;Snapshot.DodgeMotionEnd=D.MotionEnd;Snapshot.DodgeLockEnd=D.LockEnd;Snapshot.DodgeNextStart=D.NextStart;Snapshot.DodgeRestoreAt=D.RestoreAt;Snapshot.DodgeDirection=D.Direction;
    if(D.Locked(Now)){Snapshot.bLocked=true;Snapshot.bYawLocked=true;}
    Snapshot.Energy=Model->Resources().Energy();
    Snapshot.QReadyAt=FMath::Max(Model->Resources().ReadyAt(AnimeMMORPG::U03::EAction::Q),Model->SkillCooldowns().ReadyAt(AnimeMMORPG::U06::KiemVuCode::HuTram));
    Snapshot.EReadyAt=FMath::Max(Model->Resources().ReadyAt(AnimeMMORPG::U03::EAction::E),Model->SkillCooldowns().ReadyAt(AnimeMMORPG::U06::KiemVuCode::PhaThe));
    const auto& F=Model->Feint();Snapshot.FeintLockEnd=F.LockEnd;Snapshot.FeintLastSuccess=F.LastSuccess;Snapshot.FeintSequence=F.Sequence;Snapshot.FeintAction=F.ActionSequence;
    const auto& Defense=Model->Defense();Snapshot.bGuard=Defense.bGuard;Snapshot.GuardSequence=Defense.GuardSequence;Snapshot.GuardYaw=Defense.Yaw;Snapshot.Posture=Defense.Posture;
    Snapshot.bParryOpen=Defense.bParryOpen;Snapshot.ParryStart=Defense.ParryStart;Snapshot.ParryEnd=Defense.ParryEnd;Snapshot.ParryReadyAt=Defense.ParryReadyAt;
    Snapshot.HardCC=uint8(Defense.Hard);Snapshot.HardEnd=Defense.HardEnd;Snapshot.LockedBudget=Defense.LockedBudget;Snapshot.ImmuneEnd=Defense.ImmuneEnd;Snapshot.SlowFraction=Defense.Slow(Now);Snapshot.XReadyAt=Defense.XReadyAt;
    if(Before.LifeGeneration==Snapshot.LifeGeneration)
        for(TActorIterator<AU02NetworkState> N(GetWorld());N;++N)
        {
            if(Snapshot.FeintSequence>Before.FeintSequence)N->PresentAuthority(this,Snapshot.FeintAction,Snapshot.FeintLastSuccess,2);
            if(Snapshot.HardCC==uint8(AnimeMMORPG::U03::EHardCC::GuardBreak)&&Before.HardCC!=Snapshot.HardCC)N->PresentAuthority(this,Snapshot.ActionSequence,Now,4);
            if(Snapshot.XReadyAt>Before.XReadyAt)N->PresentAuthority(this,Snapshot.ActionSequence,Now,5);
        }
    if(Defense.Locked(Now)){Snapshot.bLocked=true;Snapshot.bYawLocked=true;}
    if(Defense.bGuard)Snapshot.AimYawDegrees=Defense.Yaw;
    const auto& Pending=Model->GetPendingDodge().IsSet()?Model->GetPendingDodge():Model->GetPending();OwnerAdmission.PendingCommand=Pending.IsSet()?Pending->Sequence:0;OwnerAdmission.PendingExpires=Pending.IsSet()?Pending->Receive+.15:0;
    Snapshot.TurnFromYaw=StartupTurn.FromYaw;Snapshot.TurnStartSeconds=StartupTurn.SegmentStart;
    Snapshot.LastCommand=LastCommand;Snapshot.Accepted=AcceptedCount;Snapshot.Rejected=RejectedCount;Snapshot.RejectReason=uint8(LastReject);
    const auto& Load=Model->Loadout();
    RepLoadout.Profession=uint8(Load.Profession);RepLoadout.Spec=uint8(Load.Spec);RepLoadout.RuleSet=uint8(Load.RuleSet);
    RepLoadout.LoadoutRevision=Load.LoadoutRevision;RepLoadout.bHasGuard=Load.Capabilities.bHasGuard;RepLoadout.bHasParry=Load.Capabilities.bHasParry;
    RepLoadout.bHasAimMode=Load.Capabilities.bHasAimMode;RepLoadout.bUsesAmmo=Load.Capabilities.bUsesAmmo;
    RepLoadout.SlotCodes.SetNum(AnimeMMORPG::U06::FLoadoutState::SlotCount);
    for(int32 I=0;I<AnimeMMORPG::U06::FLoadoutState::SlotCount;++I)RepLoadout.SlotCodes[I]=Load.Slots[I].Code;
    RepLoadout.bInSafeZone=Load.bInSafeZone;
    RepLoadout.bInActiveMatch=Load.bInActiveMatch;
    RepLoadout.OutOfCombatReadyAt=Load.LastHostileSeconds+10.0;
    const auto& Am=Model->Ammo();
    RepResource.CurrentAmmo=Am.Current;RepResource.MaxAmmo=Am.Max;RepResource.bReloading=Am.bReloading;
    RepResource.ReloadStart=Am.ReloadStart;RepResource.ReloadEnd=Am.ReloadEnd;
    RepResource.bAiming=Model->IsAiming();
    RepResource.bAimSteady=Model->Effects().HasTag(AnimeMMORPG::U06::ESkillTag::AimSteady,Now);
    RepResource.bParryCounterReady=Model->Effects().HasTag(AnimeMMORPG::U06::ESkillTag::ParryCounterReady,Now);
    RepResource.ParryCounterEnd=0.;
    for(const auto& Tag:Model->Effects().GetTags())
        if(Tag.Tag==AnimeMMORPG::U06::ESkillTag::ParryCounterReady && Now>=Tag.Start && Now<Tag.End)
            RepResource.ParryCounterEnd=FMath::Max(RepResource.ParryCounterEnd,Tag.End);
    RepResource.ActiveDoTCount=Model->Effects().GetDoTs().Num();
    RepResource.ActiveBuffCount=0;
    for(const auto& Mod:Model->Effects().GetStatMods())if(Now<Mod.End)++RepResource.ActiveBuffCount;
    RepResource.AttackMult=Model->Effects().GetAttackMultiplier(Now);
    RepResource.DefenseBonus=Model->Effects().GetDefenseBonus(Now);
    RepResource.MoveSpeedMult=Model->Effects().GetMoveSpeedMultiplier(Now);
    RepResource.CastMoveSpeedMult=Model->Current()?Model->Current()->GetSkillDefinition().Policy.CastMoveSpeedMultiplier:0.;
    if(const auto* A=Model->Current())
    {
        const auto& S=A->GetSkillDefinition();
        RepResource.ActiveSkillCode=S.Id.Code;
        RepResource.ActiveDeliveryKind=S.Windows.IsEmpty()?0:uint8(S.Windows[0].Delivery.Kind);
        RepResource.bActiveUnblockable=!S.Windows.IsEmpty()&&!S.Windows[0].bBlockable;
    }
    else
    {
        RepResource.ActiveSkillCode=0;
        RepResource.ActiveDeliveryKind=0;
        RepResource.bActiveUnblockable=false;
    }
    RepResource.SkillMotionEnd=Model->SkillMotion().Sequence?Model->SkillMotion().End:0.;
    RepResource.SlotReadyAt.SetNum(AnimeMMORPG::U06::FLoadoutState::SlotCount);
    for(int32 I=0;I<AnimeMMORPG::U06::FLoadoutState::SlotCount;++I)
    {
        const uint32 Code=Load.Slots[I].Code;
        double Ready=Model->SkillCooldowns().ReadyAt(Code);
        if(Code==AnimeMMORPG::U06::KiemVuCode::HuTram)Ready=FMath::Max(Ready,Model->Resources().ReadyAt(AnimeMMORPG::U03::EAction::Q));
        if(Code==AnimeMMORPG::U06::KiemVuCode::PhaThe)Ready=FMath::Max(Ready,Model->Resources().ReadyAt(AnimeMMORPG::U03::EAction::E));
        RepResource.SlotReadyAt[I]=Ready;
    }
    ++Snapshot.Revision;ApplyMotorSnapshot();
    if(Force||Before.Phase!=Snapshot.Phase||Before.ActionSequence!=Snapshot.ActionSequence||Before.AimYawDegrees!=Snapshot.AimYawDegrees||Before.Energy!=Snapshot.Energy
        ||BeforeRes.ActiveSkillCode!=RepResource.ActiveSkillCode||BeforeRes.bParryCounterReady!=RepResource.bParryCounterReady
        ||BeforeRes.CurrentAmmo!=RepResource.CurrentAmmo||BeforeRes.bReloading!=RepResource.bReloading||BeforeRes.bAiming!=RepResource.bAiming||BeforeRes.bAimSteady!=RepResource.bAimSteady
        ||BeforeLoad.LoadoutRevision!=RepLoadout.LoadoutRevision
        ||BeforeLoad.bInSafeZone!=RepLoadout.bInSafeZone||BeforeLoad.bInActiveMatch!=RepLoadout.bInActiveMatch
        ||BeforeLoad.RuleSet!=RepLoadout.RuleSet||BeforeRes.ActiveDoTCount!=RepResource.ActiveDoTCount)
        Character()->ForceNetUpdate();
    if(Before.ActionSequence!=Snapshot.ActionSequence&&Snapshot.ActionSequence)Trace(TEXT("ActionStarted"),Snapshot.StartSeconds);
}
void UU02CombatComponent::ApplyMotorSnapshot()
{
    if(auto* C=Character())
    {
        const auto* GS=GetWorld()->GetGameState();const double Now=C->HasAuthority()?Snapshot.ServerSeconds:(GS?GS->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds());
        FStartupTurn Turn;Turn.Begin(Snapshot.TurnFromYaw,Snapshot.AimYawDegrees,Snapshot.TurnStartSeconds,Snapshot.StartSeconds+Snapshot.ActiveStart);
        const bool DodgeLock=Snapshot.DodgeSequence&&Now>=Snapshot.DodgeStart&&Now<Snapshot.DodgeLockEnd;
        const double Yaw=Snapshot.bGuard?Snapshot.GuardYaw:DodgeLock?Snapshot.DodgeDirection.Rotation().Yaw:Turn.Sample(Now);
        C->GetU01Movement()->ApplyFeintAuthority(Snapshot.FeintSequence&&Now<Snapshot.FeintLockEnd);
        C->GetU01Movement()->ApplyDefenseAuthority(Snapshot.bGuard,Snapshot.SlowFraction);
        C->GetU01Movement()->ApplyU06MovementAuthority(RepResource.MoveSpeedMult,RepResource.bReloading,RepResource.bAiming,RepResource.CastMoveSpeedMult);
        C->GetU01Movement()->ApplyCombatAuthority(Snapshot.bLocked,Snapshot.bYawLocked||Snapshot.bGuard,Yaw);
        C->UpdateWeaponBlockout(RepLoadout.Profession==uint8(AnimeMMORPG::U06::EProfession::CoXa));
        if(Snapshot.bLocked)C->SetActorRotation(FRotator(0,Yaw,0));
    }
}
void UU02CombatComponent::OnRep_Snapshot()
{
    if(LastAppliedLife&&LastAppliedLife!=Snapshot.LifeGeneration)if(auto* C=Character())C->GetU01Movement()->ResetEncounterMotor();
    LastAppliedLife=Snapshot.LifeGeneration;ApplyMotorSnapshot();
}
void UU02CombatComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Function)
{
    Super::TickComponent(Dt,Type,Function);auto* C=Character();if(!C)return;const double Now=GetWorld()->GetTimeSeconds();
    if(!C->IsA<AU03Monster>()&&C->IsLocallyControlled()&&C->GetController()&&(Snapshot.bGuard||Snapshot.Phase==uint8(EPhase::Startup))&&Now-LastAimSend>=1./30)
    {
        if(Snapshot.bGuard){if(Model)ServerGuardAim_Implementation(C->GetControlRotation().Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Snapshot.GuardSequence);else ServerGuardAim(C->GetControlRotation().Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Snapshot.GuardSequence);}
        else {if(Model)ServerAim_Implementation(C->GetControlRotation().Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Snapshot.ActionSequence);else ServerAim(C->GetControlRotation().Yaw,Snapshot.PawnId,Snapshot.LifeGeneration,Snapshot.ActionSequence);}
        LastAimSend=Now;
    }
    if(!Model)ApplyMotorSnapshot();
    const auto* FeedbackClock=GetWorld()->GetGameState();const double FeedbackNow=FeedbackClock?FeedbackClock->GetServerWorldTimeSeconds():Now;
    if(FParse::Param(FCommandLine::Get(),TEXT("U03PresentationDebug")))
    {
    if(Snapshot.FeintSequence&&FeedbackNow-Snapshot.FeintLastSuccess<1.2)DrawDebugString(GetWorld(),C->GetActorLocation()+FVector(0,0,120),TEXT("< FEINT >"),nullptr,FColor::White,0,true);
    if(Snapshot.InterruptSequence&&FeedbackNow-Snapshot.InterruptTime<1.2)DrawDebugString(GetWorld(),C->GetActorLocation()+FVector(0,0,145),TEXT("// INTERRUPTED //"),nullptr,FColor::White,0,true);
    if(Snapshot.bLocked&&(Snapshot.DefinitionId==3||Snapshot.DefinitionId==4))DrawDebugString(GetWorld(),C->GetActorLocation()+FVector(0,0,100),Snapshot.Phase==uint8(EPhase::Startup)?TEXT("< STARTUP >"):Snapshot.Phase==uint8(EPhase::Active)?TEXT("!! ACTIVE !!"):TEXT("... RECOVERY ..."),nullptr,FColor::White,0,true);
    if(Snapshot.bGuard)DrawDebugBox(GetWorld(),C->GetActorLocation()+FRotator(0,Snapshot.GuardYaw,0).Vector()*45,FVector(3,35,55),FRotator(0,Snapshot.GuardYaw,0).Quaternion(),FColor::Blue,false,0,0,2);
    if(FeedbackNow-Snapshot.ParryFeedbackTime<1.2&&Snapshot.ParryFeedbackSequence)
        DrawDebugCircle(GetWorld(),C->GetActorLocation(),65+30*FMath::Clamp(FeedbackNow-Snapshot.ParryFeedbackTime,0.,1.2),32,FColor::White,false,0,0,3,FVector::ForwardVector,FVector::RightVector,false);
    if(C->IsPlayerControlled()&&C->IsLocallyControlled()&&GEngine)
    {
        FString AttackKey=TEXT("LMB");if(const auto* PC=Cast<AU01PlayerController>(C->GetController()))AttackKey=PC->GetPreferences().Keys[AnimeMMORPG::U01::Attack].GetDisplayName().ToString();
        const TCHAR* Reasons[]={TEXT("Accepted"),TEXT("Queued"),TEXT("Replaced"),TEXT("Stale"),TEXT("Invalid"),TEXT("Locked"),TEXT("Busy"),TEXT("Energy"),TEXT("Cooldown"),TEXT("Unsupported")};
        const TCHAR* ActionNames[]={TEXT("Attack 1/3"),TEXT("Attack 2/3"),TEXT("Attack 3/3"),TEXT("Q Hu Tram"),TEXT("E Pha The"),TEXT("Fixture attack")};
        GEngine->AddOnScreenDebugMessage(uint64(C->GetUniqueID())+200000,.15f,FColor::Cyan,FString::Printf(TEXT("[%s] normal attack | current %s | action %llu | energy %.0f/100 | pending %llu | %s"),*AttackKey,ActionNames[FMath::Min<int32>(Snapshot.DefinitionId,5)],Snapshot.ActionSequence,Snapshot.Energy,OwnerAdmission.PendingCommand,Reasons[FMath::Min<int32>(OwnerAdmission.Admission,9)]));
        FString DodgeKey=TEXT("Shift");if(const auto* PC=Cast<AU01PlayerController>(C->GetController()))DodgeKey=PC->GetPreferences().Keys[AnimeMMORPG::U01::Dodge].GetDisplayName().ToString();
        const auto* Clock=GetWorld()->GetGameState();const double AuthorityNow=C->HasAuthority()?Now:Clock?Clock->GetServerWorldTimeSeconds():Snapshot.ServerSeconds;
        GEngine->AddOnScreenDebugMessage(uint64(C->GetUniqueID())+210000,.15f,FColor::Yellow,FString::Printf(TEXT("%s Dodge %d/2 | recharge %.2fs | %s"),*DodgeKey,Snapshot.DodgeCharges,Snapshot.DodgeCharges<2?FMath::Max(0.,Snapshot.DodgeRestoreAt-AuthorityNow):0.,AuthorityNow<Snapshot.DodgeMotionEnd?TEXT("DODGE"):AuthorityNow<Snapshot.DodgeLockEnd?TEXT("RECOVERY"):TEXT("READY")));
        FString GuardKey=TEXT("RMB"),XKey=TEXT("X");if(const auto* PC=Cast<AU01PlayerController>(C->GetController())){GuardKey=PC->GetPreferences().Keys[AnimeMMORPG::U01::Guard].GetDisplayName().ToString();XKey=PC->GetPreferences().Keys[AnimeMMORPG::U01::EscapeCC].GetDisplayName().ToString();}
        const TCHAR* CCNames[]={TEXT("FREE"),TEXT("STUN"),TEXT("KNOCKDOWN"),TEXT("LAUNCH (fixture; no impulse)"),TEXT("GRAB"),TEXT("!! GUARD BREAK !!")};
        GEngine->AddOnScreenDebugMessage(uint64(C->GetUniqueID())+220000,.15f,FColor::White,FString::Printf(TEXT("[%s] %s | POSTURE [%.0f/100] | %s %.2fs | IMMUNE %.2fs | [%s] X %.2fs | slow %.0f%%"),*GuardKey,Snapshot.bGuard?TEXT("[BLOCK]"):TEXT("released"),Snapshot.Posture,CCNames[FMath::Min<int32>(Snapshot.HardCC,5)],FMath::Max(0.,Snapshot.HardEnd-AuthorityNow),FMath::Max(0.,Snapshot.ImmuneEnd-AuthorityNow),*XKey,FMath::Max(0.,Snapshot.XReadyAt-AuthorityNow),Snapshot.SlowFraction*100));
        FString QKey=TEXT("Q"),EKey=TEXT("E");if(const auto* PC=Cast<AU01PlayerController>(C->GetController())){QKey=PC->GetPreferences().Keys[AnimeMMORPG::U01::SkillQ].GetDisplayName().ToString();EKey=PC->GetPreferences().Keys[AnimeMMORPG::U01::SkillE].GetDisplayName().ToString();}
        const TCHAR* SkillPhase=Snapshot.bLocked?(Snapshot.Phase==uint8(EPhase::Startup)?TEXT("< STARTUP >"):Snapshot.Phase==uint8(EPhase::Active)?TEXT("!! ACTIVE !!"):TEXT("... RECOVERY ...")):TEXT("READY");
        GEngine->AddOnScreenDebugMessage(uint64(C->GetUniqueID())+230000,.15f,FColor::White,FString::Printf(TEXT("[%s] Q Hu Tram %.2fs | [%s] E Pha The %.2fs | energy %.0f/100 | %s"),*QKey,FMath::Max(0.,Snapshot.QReadyAt-AuthorityNow),*EKey,FMath::Max(0.,Snapshot.EReadyAt-AuthorityNow),Snapshot.Energy,SkillPhase));
        if(Snapshot.FeintSequence&&AuthorityNow-Snapshot.FeintLastSuccess<1.2)GEngine->AddOnScreenDebugMessage(uint64(C->GetUniqueID())+230001,.15f,FColor::White,TEXT("< FEINT > walk / action lock 0.20s"));
        if(Snapshot.InterruptSequence&&AuthorityNow-Snapshot.InterruptTime<1.2)GEngine->AddOnScreenDebugMessage(uint64(C->GetUniqueID())+230002,.15f,FColor::White,TEXT("// INTERRUPTED //"));
        if(Snapshot.DefenseEvent&&AuthorityNow-Snapshot.DefenseEventTime<1.2)GEngine->AddOnScreenDebugMessage(uint64(C->GetUniqueID())+220001,.15f,FColor::White,Snapshot.DefenseResult==2?TEXT("(( PARRY ))"):Snapshot.HardCC==5?TEXT("!! BREAK !!"):TEXT("[ BLOCK ]"));
    }
    }
}
TSharedRef<FJsonObject> UU02CombatComponent::GetDiagnostics() const
{
    auto J=MakeShared<FJsonObject>();
    J->SetStringField(TEXT("pawnId"),Snapshot.PawnId.ToString());
    J->SetStringField(TEXT("lifeId"),FString::Printf(TEXT("%s:%llu"),*Snapshot.PawnId.ToString(),Snapshot.LifeGeneration));
    J->SetStringField(TEXT("actionId"),FString::Printf(TEXT("%s:%llu:%llu"),*Snapshot.PawnId.ToString(),Snapshot.LifeGeneration,Snapshot.ActionSequence));
    J->SetStringField(TEXT("commandId"),FString::Printf(TEXT("%llu"),Model?LastCommand:Snapshot.LastCommand));
    J->SetNumberField(TEXT("life"),Snapshot.LifeGeneration); J->SetNumberField(TEXT("action"),Snapshot.ActionSequence);
    J->SetNumberField(TEXT("phase"),Snapshot.Phase); J->SetNumberField(TEXT("start"),Snapshot.StartSeconds);
    J->SetNumberField(TEXT("definitionVersion"),Snapshot.DefinitionVersion);J->SetNumberField(TEXT("definition"),Snapshot.DefinitionId);J->SetNumberField(TEXT("raw"),Snapshot.RawDamage);
    J->SetNumberField(TEXT("feintSequence"),Snapshot.FeintSequence);J->SetNumberField(TEXT("feintAction"),Snapshot.FeintAction);J->SetNumberField(TEXT("feintLockEnd"),Snapshot.FeintLockEnd);J->SetNumberField(TEXT("feintLastSuccess"),Snapshot.FeintLastSuccess);J->SetNumberField(TEXT("interruptSequence"),Snapshot.InterruptSequence);J->SetNumberField(TEXT("interruptedAction"),Snapshot.InterruptedAction);J->SetNumberField(TEXT("interruptTime"),Snapshot.InterruptTime);
    J->SetNumberField(TEXT("energy"),Snapshot.Energy);J->SetNumberField(TEXT("qReady"),Snapshot.QReadyAt);J->SetNumberField(TEXT("eReady"),Snapshot.EReadyAt);
    J->SetNumberField(TEXT("dodge"),Snapshot.DodgeSequence);J->SetNumberField(TEXT("dodgeCharges"),Snapshot.DodgeCharges);J->SetNumberField(TEXT("dodgeStart"),Snapshot.DodgeStart);J->SetNumberField(TEXT("dodgeMotionEnd"),Snapshot.DodgeMotionEnd);J->SetNumberField(TEXT("dodgeLockEnd"),Snapshot.DodgeLockEnd);J->SetNumberField(TEXT("dodgeNextStart"),Snapshot.DodgeNextStart);J->SetNumberField(TEXT("dodgeRestoreAt"),Snapshot.DodgeRestoreAt);J->SetStringField(TEXT("dodgeDirection"),Snapshot.DodgeDirection.ToString());
    J->SetStringField(TEXT("dodgeOrigin"),Snapshot.DodgeOrigin.ToString());
    J->SetNumberField(TEXT("guardSequence"),Snapshot.GuardSequence);J->SetBoolField(TEXT("guard"),Snapshot.bGuard);J->SetNumberField(TEXT("guardYaw"),Snapshot.GuardYaw);J->SetNumberField(TEXT("posture"),Snapshot.Posture);
    J->SetBoolField(TEXT("parryOpen"),Snapshot.bParryOpen);J->SetNumberField(TEXT("parryStart"),Snapshot.ParryStart);J->SetNumberField(TEXT("parryEnd"),Snapshot.ParryEnd);J->SetNumberField(TEXT("parryReady"),Snapshot.ParryReadyAt);
    J->SetNumberField(TEXT("hardCC"),Snapshot.HardCC);J->SetNumberField(TEXT("hardEnd"),Snapshot.HardEnd);J->SetNumberField(TEXT("lockedBudget"),Snapshot.LockedBudget);J->SetNumberField(TEXT("immuneEnd"),Snapshot.ImmuneEnd);J->SetNumberField(TEXT("slow"),Snapshot.SlowFraction);J->SetNumberField(TEXT("xReady"),Snapshot.XReadyAt);
    J->SetNumberField(TEXT("parryFeedbackSequence"),Snapshot.ParryFeedbackSequence);J->SetNumberField(TEXT("parryFeedbackTime"),Snapshot.ParryFeedbackTime);J->SetNumberField(TEXT("defenseEvent"),Snapshot.DefenseEvent);J->SetNumberField(TEXT("defenseResult"),Snapshot.DefenseResult);J->SetNumberField(TEXT("defenseEventTime"),Snapshot.DefenseEventTime);
    J->SetNumberField(TEXT("admission"),OwnerAdmission.Admission);J->SetNumberField(TEXT("pendingCommand"),OwnerAdmission.PendingCommand);
    J->SetNumberField(TEXT("pendingExpires"),OwnerAdmission.PendingExpires);J->SetNumberField(TEXT("queued"),QueuedCount);J->SetNumberField(TEXT("replaced"),ReplacedCount);
    J->SetNumberField(TEXT("activeStart"),Snapshot.StartSeconds+Snapshot.ActiveStart); J->SetNumberField(TEXT("activeEnd"),Snapshot.StartSeconds+Snapshot.ActiveEnd);
    J->SetNumberField(TEXT("end"),Snapshot.StartSeconds+Snapshot.Duration); J->SetNumberField(TEXT("serverSnapshotSeconds"),Snapshot.ServerSeconds);
    J->SetNumberField(TEXT("gameplayBodyYaw"),Character()?Character()->GetActorRotation().Yaw:0.);
    J->SetNumberField(TEXT("meshWorldYaw"),Character()?Character()->GetMesh()->GetComponentRotation().Yaw:0.);
    J->SetNumberField(TEXT("aimYaw"),Snapshot.AimYawDegrees);
    J->SetNumberField(TEXT("turnFromYaw"),Snapshot.TurnFromYaw);
    J->SetNumberField(TEXT("turnStart"),Snapshot.TurnStartSeconds);
    const auto* Clock=GetWorld()->GetGameState();const double ServerNow=Model?GetWorld()->GetTimeSeconds():(Clock?Clock->GetServerWorldTimeSeconds():Snapshot.ServerSeconds);
    J->SetNumberField(TEXT("actionSeconds"),ServerNow-Snapshot.StartSeconds);
    J->SetNumberField(TEXT("yaw"),Snapshot.AimYawDegrees); J->SetBoolField(TEXT("locked"),Snapshot.bLocked);
    J->SetBoolField(TEXT("yawLocked"),Snapshot.bYawLocked); J->SetNumberField(TEXT("accepted"),Model?AcceptedCount:Snapshot.Accepted);
    J->SetNumberField(TEXT("rejected"),Model?RejectedCount:Snapshot.Rejected); J->SetNumberField(TEXT("lastReject"),Model?uint8(LastReject):Snapshot.RejectReason);
    J->SetNumberField(TEXT("command"),Model?LastCommand:Snapshot.LastCommand); J->SetNumberField(TEXT("intervals"),IntervalCount);
    J->SetNumberField(TEXT("lastSliceBegin"),LastInterval.BeginSeconds); J->SetNumberField(TEXT("lastSliceEnd"),LastInterval.EndSeconds);
    if(auto* W=GetWorld()->GetSubsystem<UU02CollisionWorld>())
    {J->SetNumberField(TEXT("geometryConfirmed"),W->Confirmed.Num());J->SetNumberField(TEXT("geometryQueries"),W->Queries);J->SetNumberField(TEXT("geometryBlocked"),W->Blocked);J->SetNumberField(TEXT("geometryUnsupportedShapes"),W->UnsupportedObstructions);
        J->SetNumberField(TEXT("damageResults"),W->DamageResults.Num());J->SetNumberField(TEXT("critRolls"),W->CritRolls);J->SetNumberField(TEXT("fixtureCritRoll"),W->FixtureCritRoll);
        if(!W->DamageResults.IsEmpty())
        {
            const auto& R=W->DamageResults.Last();J->SetNumberField(TEXT("lastDamage"),R.Result.Damage);J->SetNumberField(TEXT("lastAbsorbed"),R.Result.Absorbed);
            J->SetNumberField(TEXT("lastTargetHP"),R.Result.AfterHP);J->SetBoolField(TEXT("lastCrit"),R.Result.bCrit);J->SetBoolField(TEXT("lastDeath"),R.Result.bDied);
            J->SetStringField(TEXT("lastDamageTarget"),R.Hit.Id.Target.Pawn.ToString());J->SetNumberField(TEXT("lastDamageTargetLife"),R.Hit.Id.Target.Generation);
        }}
    J->SetNumberField(TEXT("u06Profession"),RepLoadout.Profession);
    J->SetNumberField(TEXT("u06Spec"),RepLoadout.Spec);
    J->SetNumberField(TEXT("u06RuleSet"),RepLoadout.RuleSet);
    J->SetNumberField(TEXT("u06LoadoutRevision"),double(RepLoadout.LoadoutRevision));
    J->SetNumberField(TEXT("u06ActiveSkillCode"),double(RepResource.ActiveSkillCode));
    J->SetBoolField(TEXT("u06ParryCounterReady"),RepResource.bParryCounterReady);
    J->SetBoolField(TEXT("u06ActiveUnblockable"),RepResource.bActiveUnblockable);
    J->SetNumberField(TEXT("u06Ammo"),RepResource.CurrentAmmo);
    J->SetNumberField(TEXT("u06MaxAmmo"),RepResource.MaxAmmo);
    J->SetBoolField(TEXT("u06Reloading"),RepResource.bReloading);
    J->SetBoolField(TEXT("u06Aiming"),RepResource.bAiming);
    J->SetBoolField(TEXT("u06AimSteady"),RepResource.bAimSteady);
    if(Character()&&Character()->GetPlayerState())J->SetNumberField(TEXT("pingMs"),double(Character()->GetPlayerState()->GetPingInMilliseconds()));
    if(Character()&&Character()->Vital)J->SetObjectField(TEXT("vital"),Character()->Vital->GetDiagnostics());
    return J;
}
void UU02CombatComponent::Trace(const TCHAR* Event, double GameplaySeconds, const FString& Detail) const
{
    auto J=GetDiagnostics(); const auto* C=Character();
    J->SetNumberField(TEXT("phase"),Snapshot.Phase);
    FString SHA,Run; FParse::Value(FCommandLine::Get(),TEXT("U02SourceSHA="),SHA); FParse::Value(FCommandLine::Get(),TEXT("U02RunId="),Run);
    J->SetStringField(TEXT("sourceSHA"),SHA); J->SetStringField(TEXT("runId"),Run); J->SetStringField(TEXT("event"),Event);
    J->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601()); J->SetNumberField(TEXT("pid"),FPlatformProcess::GetCurrentProcessId());
    J->SetStringField(TEXT("world"),GetWorld()->GetPathName()); J->SetNumberField(TEXT("worldType"),int32(GetWorld()->WorldType));
    J->SetNumberField(TEXT("netMode"),int32(GetWorld()->GetNetMode())); J->SetStringField(TEXT("pawn"),GetPathNameSafe(C));
    J->SetStringField(TEXT("owner"),GetPathNameSafe(C?C->GetOwner():nullptr));
    J->SetNumberField(TEXT("localRole"),C?int32(C->GetLocalRole()):0); J->SetNumberField(TEXT("remoteRole"),C?int32(C->GetRemoteRole()):0);
    J->SetNumberField(TEXT("gameplaySeconds"),GameplaySeconds); J->SetNumberField(TEXT("observedSeconds"),GetWorld()->GetTimeSeconds());
    J->SetStringField(TEXT("detail"),Detail);
    if(U04C1::Enabled(GetWorld())){U04C1::Event(GetWorld(),Event,J);return;}
    if(U04B::Enabled(GetWorld())){U04B::Event(GetWorld(),Event,J);return;}
    FString Text; FJsonSerializer::Serialize(J,TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
    UE_LOG(LogU02Combat,Display,TEXT("U02B_EVENT %s"),*Text);
}

void UU02CombatComponent::SendNetworkFixtureProbe(const FString& Kind)
{
#if !UE_BUILD_SHIPPING
    if(!FParse::Param(FCommandLine::Get(),TEXT("U02FProbe"))||!Character()||!Character()->IsLocallyControlled()||!GetWorld()->GetMapName().EndsWith(TEXT("L_NetworkLab")))return;
    if(Kind==TEXT("duplicate"))ServerAttack(LastSentCommand,GetWorld()->GetTimeSeconds(),0,Snapshot.PawnId,LastSentLife);
    if(Kind==TEXT("stale"))ServerAttack(LastSentCommand+1,GetWorld()->GetTimeSeconds(),0,Snapshot.PawnId,Snapshot.LifeGeneration-1);
    if(Kind==TEXT("nan"))ServerAttack(FMath::Max(LastSentCommand,Snapshot.LastCommand)+1,GetWorld()->GetTimeSeconds(),std::numeric_limits<double>::quiet_NaN(),Snapshot.PawnId,Snapshot.LifeGeneration);
    if(Kind==TEXT("other"))for(TActorIterator<AU01Character> It(GetWorld());It;++It)if(*It!=Character()){It->Combat->ServerAttack(1,0,0,It->NetworkPawnId,It->Combat->Snapshot.LifeGeneration);break;}
    if(Kind==TEXT("dodgeduplicate"))ServerCombat(uint8(AnimeMMORPG::U03::ECommand::Dodge),LastSentCommand,0,0,Snapshot.PawnId,LastSentLife,FVector2D(1,0));
    if(Kind==TEXT("dodgestale"))ServerCombat(uint8(AnimeMMORPG::U03::ECommand::Dodge),LastSentCommand+1,0,0,Snapshot.PawnId,Snapshot.LifeGeneration-1,FVector2D(1,0));
    if(Kind==TEXT("dodgenan"))ServerCombat(uint8(AnimeMMORPG::U03::ECommand::Dodge),LastSentCommand+1,0,std::numeric_limits<double>::quiet_NaN(),Snapshot.PawnId,Snapshot.LifeGeneration,FVector2D(1,0));
    if(Kind==TEXT("dodgeother"))for(TActorIterator<AU01Character> It(GetWorld());It;++It)if(*It!=Character()){It->Combat->ServerCombat(uint8(AnimeMMORPG::U03::ECommand::Dodge),1,0,0,It->NetworkPawnId,It->Combat->Snapshot.LifeGeneration,FVector2D(1,0));break;}
    // No damage/HP payload exists in the gameplay RPC schema.
    Trace(TEXT("ClientProbe"),GetWorld()->GetTimeSeconds(),Kind);
#endif
}
