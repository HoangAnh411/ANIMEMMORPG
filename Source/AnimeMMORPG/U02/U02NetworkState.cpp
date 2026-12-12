#include "U02NetworkState.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "U06/U06SparringArena.h"
#include "U03/U03Encounter.h"
#include "U02CombatComponent.h"
#include "U02VitalComponent.h"
#include "U02LabDummy.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U01/U01AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "HAL/IConsoleManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Policies/CondensedJsonPrintPolicy.h"
DEFINE_LOG_CATEGORY_STATIC(LogU02Network,Log,All);
using namespace AnimeMMORPG::U02;
namespace {
FString Json(TSharedRef<FJsonObject> J){FString S;FJsonSerializer::Serialize(J,TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&S));return S;}
TSharedRef<FJsonObject> ResultJson(const FU02ConfirmedResult& R){auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("serial"),R.Serial);J->SetStringField(TEXT("encounter"),R.EncounterId.ToString());J->SetNumberField(TEXT("encounterRevision"),R.EncounterRevision);J->SetStringField(TEXT("source"),R.Source.ToString());J->SetNumberField(TEXT("sourceLife"),R.SourceLife);J->SetNumberField(TEXT("action"),R.Action);J->SetStringField(TEXT("target"),R.Target.ToString());J->SetNumberField(TEXT("targetLife"),R.TargetLife);J->SetNumberField(TEXT("hurtbox"),R.Hurtbox);J->SetNumberField(TEXT("timestamp"),R.Timestamp);J->SetNumberField(TEXT("definition"),R.DefinitionId);J->SetNumberField(TEXT("raw"),R.RawDamage);J->SetNumberField(TEXT("damage"),R.Damage);J->SetNumberField(TEXT("absorbed"),R.Absorbed);J->SetNumberField(TEXT("hp"),R.HP);J->SetBoolField(TEXT("crit"),R.Crit);J->SetBoolField(TEXT("death"),R.Death);J->SetNumberField(TEXT("defense"),R.Defense);J->SetBoolField(TEXT("interrupted"),R.Interrupted);J->SetNumberField(TEXT("interruptedAction"),R.InterruptedAction);J->SetNumberField(TEXT("definitionVersion"),R.DefinitionVersion);return J;}
}
AU02NetworkState::AU02NetworkState(){bReplicates=true;bAlwaysRelevant=true;PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostPhysics;}
void AU02NetworkState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(AU02NetworkState,Results);DOREPLIFETIME(AU02NetworkState,PresentationEvents);DOREPLIFETIME(AU02NetworkState,CritMode);DOREPLIFETIME_CONDITION(AU02NetworkState,InitialHistorySerial,COND_InitialOnly);}
void AU02NetworkState::Confirm(const UU02CollisionWorld::FConfirmedDamage& D)
{
    if(!HasAuthority())return;FU02ConfirmedResult R;R.Serial=++NextSerial;InitialHistorySerial=NextSerial;R.Source=D.Hit.Id.Action.Source.Pawn;R.SourceLife=D.Hit.Id.Action.Source.Generation;R.Action=D.Hit.Id.Action.Sequence;R.Target=D.Hit.Id.Target.Pawn;R.TargetLife=D.Hit.Id.Target.Generation;R.Hurtbox=D.Hit.HurtboxId;R.Timestamp=D.Hit.TimestampSeconds;R.DefinitionId=D.Hit.DefinitionId;R.RawDamage=D.Hit.RawDamage;R.Damage=D.Result.Damage;R.Absorbed=D.Result.Absorbed;R.HP=D.Result.AfterHP;R.Crit=D.Result.bCrit;R.Death=D.Result.bDied;R.Defense=D.Result.Defense;R.Interrupted=D.bInterrupted;R.InterruptedAction=D.InterruptedAction;R.DefinitionVersion=D.Hit.DefinitionVersion;for(TActorIterator<AU03Encounter> E(GetWorld());E;++E)if(E->GetSnapshot().Player&&E->GetSnapshot().Monster&&(E->GetSnapshot().Player->NetworkPawnId==R.Source||E->GetSnapshot().Monster->NetworkPawnId==R.Source)){R.EncounterId=E->GetSnapshot().Id;R.EncounterRevision=E->GetSnapshot().Revision;break;}Results.Add(R);if(Results.Num()>64)Results.RemoveAt(0,Results.Num()-64);ForceNetUpdate();OnRep_Results();
}
void AU02NetworkState::OnRep_Results()
{
    for(const auto& R:Results)if(R.Serial>LastSeenSerial){UE_LOG(LogU02Network,Display,TEXT("U02F_RESULT %s"),*Json(ResultJson(R)));LastSeenSerial=R.Serial;}
}
void AU02NetworkState::PresentAuthority(UU02CombatComponent* Subject,uint64 Action,double At,uint8 Kind)
{
    if(!HasAuthority()||!Subject||!Kind)return;
    const auto& S=Subject->GetCombatSnapshot();FU02ConfirmedResult R;
    R.Serial=++NextSerial;InitialHistorySerial=NextSerial;R.PresentationKind=Kind;R.Source=S.PawnId;R.SourceLife=S.LifeGeneration;
    R.Target=S.PawnId;R.TargetLife=S.LifeGeneration;R.Action=Action;R.Timestamp=At;
    R.EncounterId=S.EncounterId;R.EncounterRevision=S.EncounterRevision;
    PresentationEvents.Add(R);if(PresentationEvents.Num()>64)PresentationEvents.RemoveAt(0,PresentationEvents.Num()-64);ForceNetUpdate();
}
void AU02NetworkState::Tick(float Dt)
{
    Super::Tick(Dt);
    if(HasAuthority()){const double R=GetWorld()->GetSubsystem<UU02CollisionWorld>()->FixtureCritRoll;const int32 M=R<0?0:R<.05?2:1;if(M!=CritMode){CritMode=M;ForceNetUpdate();}}
    if(FParse::Param(FCommandLine::Get(),TEXT("U02FProbe")))
    {if(HasAuthority())ProcessFixture();else ProcessClientProbe();ProbeElapsed+=Dt;if(ProbeElapsed>=.1f){ProbeElapsed=0;EmitState();}}
    if(GetNetMode()!=NM_DedicatedServer&&GEngine&&FParse::Param(FCommandLine::Get(),TEXT("U03PresentationDebug")))
    {
        AU01Character* Local=nullptr;for(TActorIterator<AU01Character> It(GetWorld());It;++It)if(It->IsPlayerControlled()&&It->IsLocallyControlled())Local=*It;
        if(Local){const auto V=Local->Vital->GetSnapshot();GEngine->AddOnScreenDebugMessage(290001,.2f,FColor::White,FString::Printf(TEXT("U02-F | HP %d/%d | shield %d | server confirmed %d | %s"),V.HP,V.MaxHP,V.Shield,Results.Num(),CritMode==0?TEXT("server crit5%"):CritMode==1?TEXT("FIXTURE CRIT OFF"):TEXT("FIXTURE CRIT FORCED")));}
        if(!Results.IsEmpty()){const auto& R=Results.Last();const double Now=GetWorld()->GetGameState()?GetWorld()->GetGameState()->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();bool CurrentLife=false;for(TActorIterator<AU02LabDummy> It(GetWorld());It;++It)if(It->NetworkPawnId==R.Target&&It->Vital->GetSnapshot().Generation==R.TargetLife)CurrentLife=true;if(CurrentLife&&Now-R.Timestamp<1.5)GEngine->AddOnScreenDebugMessage(290002,.2f,FColor::Green,FString::Printf(TEXT("CONFIRMED action %llu | damage %d | absorbed %d | HP %d%s%s"),R.Action,R.Damage,R.Absorbed,R.HP,R.Crit?TEXT(" CRIT"):TEXT(""),R.Death?TEXT(" DEFEATED"):TEXT("")));}
    }
}
void AU02NetworkState::EmitState()
{
    auto J=MakeShared<FJsonObject>();FString SHA,Run;FParse::Value(FCommandLine::Get(),TEXT("U02SourceSHA="),SHA);FParse::Value(FCommandLine::Get(),TEXT("U02RunId="),Run);
    J->SetStringField(TEXT("sourceSHA"),SHA);J->SetStringField(TEXT("run"),Run);J->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());J->SetNumberField(TEXT("pid"),FPlatformProcess::GetCurrentProcessId());J->SetNumberField(TEXT("time"),GetWorld()->GetTimeSeconds());J->SetNumberField(TEXT("netMode"),GetNetMode());J->SetNumberField(TEXT("worldType"),GetWorld()->WorldType);J->SetStringField(TEXT("world"),GetWorld()->GetPathName());J->SetNumberField(TEXT("critMode"),CritMode);J->SetNumberField(TEXT("localPlayers"),GetGameInstance()?GetGameInstance()->GetNumLocalPlayers():0);
    for(const TCHAR* Name:{TEXT("t.MaxFPS"),TEXT("r.ScreenPercentage"),TEXT("r.Streaming.PoolSize"),TEXT("r.LumenScene.SurfaceCache.AtlasSize"),TEXT("r.RenderTargetPoolMin"),TEXT("t.IdleWhenNotForeground"),TEXT("r.Lumen.DiffuseIndirect.Allow"),TEXT("r.Lumen.Reflections.Allow"),TEXT("r.Shadow.Virtual.Enable"),TEXT("r.ShadowQuality")})if(auto* V=IConsoleManager::Get().FindConsoleVariable(Name))J->SetNumberField(Name,V->GetFloat());
    TArray<TSharedPtr<FJsonValue>> Pawns,Targets,Events;
    for(TActorIterator<AU01Character> It(GetWorld());It;++It){auto P=It->Combat->GetDiagnostics();P->SetStringField(TEXT("id"),It->NetworkPawnId.ToString());P->SetBoolField(TEXT("local"),It->IsLocallyControlled());P->SetNumberField(TEXT("role"),It->GetLocalRole());P->SetNumberField(TEXT("remoteRole"),It->GetRemoteRole());P->SetStringField(TEXT("owner"),GetPathNameSafe(It->GetOwner()));P->SetStringField(TEXT("position"),It->GetActorLocation().ToString());P->SetNumberField(TEXT("speed"),It->GetVelocity().Size2D());P->SetObjectField(TEXT("vital"),It->Vital->GetDiagnostics());P->SetNumberField(TEXT("lockMask"),It->GetU01Movement()->GetLockMask());P->SetBoolField(TEXT("montage"),It->GetMesh()->GetAnimInstance()&&It->GetMesh()->GetAnimInstance()->IsAnyMontagePlaying());if(auto* PC=Cast<AU01PlayerController>(It->GetController()))P->SetNumberField(TEXT("control"),int32(PC->ControlState));Pawns.Add(MakeShared<FJsonValueObject>(P));}
    for(TActorIterator<AU02LabDummy> It(GetWorld());It;++It){auto T=It->Vital->GetDiagnostics();T->SetStringField(TEXT("id"),It->NetworkPawnId.ToString());T->SetNumberField(TEXT("identityLife"),It->LifeGeneration);T->SetStringField(TEXT("position"),It->GetActorLocation().ToString());Targets.Add(MakeShared<FJsonValueObject>(T));}
    TArray<TSharedPtr<FJsonValue>> Encounters;for(TActorIterator<AU03Encounter> E(GetWorld());E;++E){const auto S=E->GetSnapshot();auto X=MakeShared<FJsonObject>();X->SetStringField(TEXT("id"),S.Id.ToString());X->SetNumberField(TEXT("revision"),S.Revision);X->SetNumberField(TEXT("result"),S.Result);X->SetNumberField(TEXT("ai"),S.AI);X->SetBoolField(TEXT("closed"),S.bClosed);X->SetStringField(TEXT("owner"),S.OwnerLabel);X->SetStringField(TEXT("player"),S.Player?S.Player->NetworkPawnId.ToString():TEXT(""));X->SetStringField(TEXT("monster"),S.Monster?S.Monster->NetworkPawnId.ToString():TEXT(""));Encounters.Add(MakeShared<FJsonValueObject>(X));}J->SetArrayField(TEXT("encounters"),Encounters);
    if(const auto* Arena=AU06SparringArena::GetActive(GetWorld()))
    {
        const auto& S=Arena->GetSnapshot();
        auto Sp=MakeShared<FJsonObject>();
        Sp->SetNumberField(TEXT("state"),S.State);Sp->SetNumberField(TEXT("ruleSet"),S.RuleSet);Sp->SetNumberField(TEXT("round"),S.RoundNumber);
        Sp->SetStringField(TEXT("fighterA"),S.FighterA?S.FighterA->NetworkPawnId.ToString():TEXT(""));
        Sp->SetStringField(TEXT("fighterB"),S.FighterB?S.FighterB->NetworkPawnId.ToString():TEXT(""));
        Sp->SetStringField(TEXT("winnerPawn"),S.WinnerPawnId.ToString());Sp->SetStringField(TEXT("winnerLabel"),S.WinnerLabel);
        J->SetObjectField(TEXT("sparring"),Sp);
    }
    for(const auto& R:Results)Events.Add(MakeShared<FJsonValueObject>(ResultJson(R)));J->SetArrayField(TEXT("pawns"),Pawns);J->SetArrayField(TEXT("targets"),Targets);J->SetArrayField(TEXT("results"),Events);UE_LOG(LogU02Network,Display,TEXT("U02F_STATE %s"),*Json(J));
}
void AU02NetworkState::ProcessFixture()
{
#if !UE_BUILD_SHIPPING
    for(TActorIterator<AU03Encounter> E(GetWorld());E;++E)if(!E->GetSnapshot().bClosed)return; // Legacy fixture controller never runs alongside C2 gameplay.
    FString File,Command;if(!FParse::Value(FCommandLine::Get(),TEXT("U02FCommands="),File)||!FFileHelper::LoadFileToString(Command,*File)||Command==LastFixtureCommand)return;LastFixtureCommand=Command;
    TArray<FString> A;Command.ParseIntoArrayWS(A);if(A.Num()<2)return;const FString Mode=A[1];auto* W=GetWorld()->GetSubsystem<UU02CollisionWorld>();W->DrainAt(GetWorld()->GetTimeSeconds());
    if(Mode.StartsWith(TEXT("b2-")))W->StartDefenseFixture(Mode.Mid(3));
    else if(Mode==TEXT("shield")){for(TActorIterator<AU02LabDummy> It(GetWorld());It;++It)It->Vital->AddFixtureShield(1,40,GetWorld()->GetTimeSeconds()+60,GetWorld()->GetTimeSeconds());}
    else if(Mode==TEXT("crit"))W->SetLabCritRoll(0);
    else if(Mode==TEXT("reset"))W->ResetLabDummies();
    else if(Mode==TEXT("concurrent")){for(TActorIterator<AU01Character> It(GetWorld());It;++It){const bool Locked=(It->GetU01Movement()->GetLockMask()&uint8(EU01MotorLock::Control))!=0;It->GetU01Movement()->SetControlLocked(false);It->Combat->SetControlPlaying(true);It->Combat->SubmitAttackIntent(It->Combat->GetLastCommand()+1,0,0);It->GetU01Movement()->SetControlLocked(Locked);It->Combat->SetControlPlaying(!Locked);}}
    else if(Mode.StartsWith(TEXT("u06-")))
    {
        TArray<AU01Character*> P;for(TActorIterator<AU01Character> It(GetWorld());It;++It)if(!It->IsA<AU03Monster>())P.Add(*It);
        P.Sort([](const AU01Character& X,const AU01Character& Y){return X.NetworkPawnId<Y.NetworkPawnId;});
        const double Now=GetWorld()->GetTimeSeconds();
        if(Mode==TEXT("u06-setup"))
        {
            W->bCharacterFixtureTargets=true;W->SetLabCritRoll(0.5);
            const double Dist=A.Num()>=3?FCString::Atod(*A[2]):150.;
            const double BaseX=A.Num()>=4?FCString::Atod(*A[3]):0.;
            const double BaseY=A.Num()>=5?FCString::Atod(*A[4]):-6000.;
            for(int32 I=0;I<P.Num();++I)
            {
                auto* C=P[I];C->GetU01Movement()->ResetFixtureState();
                C->GetU01Movement()->SetControlLocked(false);C->Combat->SetControlPlaying(true);
                C->Combat->SetSafeZoneAuthority(true);
                const FVector Pos(I==0?BaseX:(BaseX+Dist),BaseY,110.);
                const FRotator Rot(0.,I==0?0.:180.,0.);
                C->SetActorLocation(Pos,false,nullptr,ETeleportType::TeleportPhysics);
                C->SetActorRotation(Rot);C->GetU01Movement()->ForceReplicationUpdate();C->GetU01Movement()->ForceClientAdjustment();
                if(auto* PC=Cast<APlayerController>(C->GetController())){PC->SetControlRotation(Rot);PC->ClientSetLocation(Pos,Rot);}
            }
        }
        else if(Mode==TEXT("u06-slot")&&A.Num()>=4)
        {
            const int32 Idx=FCString::Atoi(*A[2]),Slot=FCString::Atoi(*A[3]);
            if(P.IsValidIndex(Idx)){const double Yaw=A.Num()>=5?FCString::Atod(*A[4]):P[Idx]->GetActorRotation().Yaw;P[Idx]->Combat->SetControlPlaying(true);P[Idx]->Combat->SubmitSkillSlotIntent(uint8(Slot),P[Idx]->Combat->GetLastCommand()+1,Now,Yaw,0.);}
        }
        else if(Mode==TEXT("u06-attack")&&A.Num()>=3)
        {
            const int32 Idx=FCString::Atoi(*A[2]);
            if(P.IsValidIndex(Idx)){const double Yaw=A.Num()>=4?FCString::Atod(*A[3]):P[Idx]->GetActorRotation().Yaw;P[Idx]->Combat->SetControlPlaying(true);P[Idx]->Combat->SubmitAttackIntent(P[Idx]->Combat->GetLastCommand()+1,Now,Yaw);}
        }
        else if(Mode==TEXT("u06-guard")&&A.Num()>=3)
        {
            const int32 Idx=FCString::Atoi(*A[2]);
            if(P.IsValidIndex(Idx)){const double Yaw=A.Num()>=4?FCString::Atod(*A[3]):P[Idx]->GetActorRotation().Yaw;P[Idx]->Combat->SetControlPlaying(true);P[Idx]->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::Guard,P[Idx]->Combat->GetLastCommand()+1,Now,Yaw);}
        }
        else if(Mode==TEXT("u06-guardrelease")&&A.Num()>=3)
        {
            const int32 Idx=FCString::Atoi(*A[2]);
            if(P.IsValidIndex(Idx)){P[Idx]->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::GuardRelease,P[Idx]->Combat->GetLastCommand()+1,Now,P[Idx]->GetActorRotation().Yaw);}
        }
        else if(Mode==TEXT("u06-spec")&&A.Num()>=4)
        {
            const int32 Idx=FCString::Atoi(*A[2]),SpecIdx=FCString::Atoi(*A[3]);
            if(P.IsValidIndex(Idx))
            {
                const auto Spec=static_cast<AnimeMMORPG::U06::ESpecTag>(FMath::Clamp(SpecIdx,0,2));
                FString Why;
                P[Idx]->Combat->ApplyBuildSwitchClean(AnimeMMORPG::U06::EProfession::KiemVu,Spec,AnimeMMORPG::U06::DefaultKiemVuSlots(Spec),Now,Why);
            }
        }
        else if(Mode==TEXT("u06-ruleset")&&A.Num()>=4)
        {
            const int32 Idx=FCString::Atoi(*A[2]),Rule=FCString::Atoi(*A[3]);
            if(P.IsValidIndex(Idx))P[Idx]->Combat->SetRuleSetAuthority(Rule?AnimeMMORPG::U06::ERuleSet::PvP:AnimeMMORPG::U06::ERuleSet::PvE);
        }
        else if(Mode==TEXT("u06-class")&&A.Num()>=5)
        {
            const int32 Idx=FCString::Atoi(*A[2]),ProfIdx=FCString::Atoi(*A[3]),SpecIdx=FCString::Atoi(*A[4]);
            if(P.IsValidIndex(Idx))
            {
                const auto Prof=ProfIdx==1?AnimeMMORPG::U06::EProfession::CoXa:AnimeMMORPG::U06::EProfession::KiemVu;
                const auto Spec=static_cast<AnimeMMORPG::U06::ESpecTag>(FMath::Clamp(SpecIdx,0,2));
                const auto Slots=Prof==AnimeMMORPG::U06::EProfession::CoXa?AnimeMMORPG::U06::DefaultCoXaSlots(Spec):AnimeMMORPG::U06::DefaultKiemVuSlots(Spec);
                FString Why;
                P[Idx]->Combat->ApplyBuildSwitchClean(Prof,Spec,Slots,Now,Why);
            }
        }
        else if(Mode==TEXT("u06-aim")&&A.Num()>=4)
        {
            const int32 Idx=FCString::Atoi(*A[2]),On=FCString::Atoi(*A[3]);
            if(P.IsValidIndex(Idx))P[Idx]->Combat->SubmitAimIntent(On!=0,P[Idx]->Combat->GetLastCommand()+1,Now,P[Idx]->GetActorRotation().Yaw);
        }
        else if(Mode==TEXT("u06-reload")&&A.Num()>=3)
        {
            const int32 Idx=FCString::Atoi(*A[2]);
            if(P.IsValidIndex(Idx))P[Idx]->Combat->SubmitReloadIntent(P[Idx]->Combat->GetLastCommand()+1,Now,P[Idx]->GetActorRotation().Yaw);
        }
        else if(Mode==TEXT("u06-dodge")&&A.Num()>=5)
        {
            const int32 Idx=FCString::Atoi(*A[2]);
            const double DX=FCString::Atod(*A[3]),DY=FCString::Atod(*A[4]);
            if(P.IsValidIndex(Idx)){P[Idx]->Combat->SetControlPlaying(true);P[Idx]->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::Dodge,P[Idx]->Combat->GetLastCommand()+1,Now,P[Idx]->GetActorRotation().Yaw,FVector2D(DX,DY));}
        }
        else if(Mode==TEXT("u06-sparring-ruleset")&&A.Num()>=3)
        {
            if(auto* Arena=AU06SparringArena::GetActive(GetWorld()))
                Arena->SetRuleSet(A[2].Equals(TEXT("PvP"),ESearchCase::IgnoreCase)?AnimeMMORPG::U06::ERuleSet::PvP:AnimeMMORPG::U06::ERuleSet::PvE);
        }
        else if(Mode==TEXT("u06-sparring-start"))
        {
            W->SetLabCritRoll(0.5);
            if(auto* Arena=AU06SparringArena::GetActive(GetWorld()))Arena->StartRound(Now);
        }
        else if(Mode==TEXT("u06-sparring-stage"))
        {
            if(auto* Arena=AU06SparringArena::GetActive(GetWorld()))Arena->ReturnToStaging(Now);
        }
        else if(Mode==TEXT("u06-sparring-pos")&&A.Num()>=3)
        {
            const double Dist=FCString::Atod(*A[2]);
            if(auto* Arena=AU06SparringArena::GetActive(GetWorld()))
            {
                const auto& S=Arena->GetSnapshot();
                if(S.FighterA&&S.FighterB)
                {
                    const FVector Mid=FVector(14000.,-1200.,98.15);
                    S.FighterA->SetActorTransform(FTransform(FRotator(0,0,0),Mid+FVector(-Dist*0.5,0,0)),false,nullptr,ETeleportType::TeleportPhysics);
                    S.FighterB->SetActorTransform(FTransform(FRotator(0,180,0),Mid+FVector(Dist*0.5,0,0)),false,nullptr,ETeleportType::TeleportPhysics);
                    W->RebaseResetSubject(S.FighterA);W->RebaseResetSubject(S.FighterB);
                }
            }
        }
        else if(Mode==TEXT("u06-sparring-hp")&&A.Num()>=4)
        {
            // Bring target HP close to lethal via authoritative Resolve/Apply for fast live-matchup finish proof without cheating client RPC.
            const int32 Idx=FCString::Atoi(*A[2]);
            const int32 DamageAmt=FCString::Atoi(*A[3]);
            if(P.IsValidIndex(Idx)&&P[Idx]->Vital&&DamageAmt>0)
            {
                P[Idx]->Vital->ApplyResolvedDoT(DamageAmt,1.0,Now,0.0);
            }
        }
    }
    else
    {
        W->SetLabCritRoll(1.-1e-9);W->ResetLabDummies();TArray<AU01Character*> P;for(TActorIterator<AU01Character> It(GetWorld());It;++It)P.Add(*It);P.Sort([](const AU01Character& X,const AU01Character& Y){return X.NetworkPawnId<Y.NetworkPawnId;});
        const int Lane=Mode==TEXT("wall")?1:Mode==TEXT("partial")?2:0;
        for(int I=0;I<P.Num();++I){auto* C=P[I];C->GetU01Movement()->ResetFixtureState();FVector Pos(Mode==TEXT("miss")?-450:0,-6000-1000*Lane+(I?50:-50),110);C->SetActorLocation(Pos,false,nullptr,ETeleportType::TeleportPhysics);C->SetActorRotation(FRotator::ZeroRotator);C->GetU01Movement()->ForceReplicationUpdate();C->GetU01Movement()->ForceClientAdjustment();if(auto* PC=Cast<APlayerController>(C->GetController())){PC->SetControlRotation(FRotator::ZeroRotator);PC->ClientSetLocation(Pos,FRotator::ZeroRotator);}}
        if(Mode==TEXT("lethal")){for(TActorIterator<AU02LabDummy> It(GetWorld());It;++It){FHitCandidate H;H.Id.Target={It->NetworkPawnId,It->LifeGeneration};for(int I=0;I<9;++I)It->Vital->ApplyResolved(H,1,.5);}}
    }
    UE_LOG(LogU02Network,Display,TEXT("U02F_FIXTURE %s"),*Command);EmitState();
#endif
}

void AU02NetworkState::ProcessClientProbe()
{
#if !UE_BUILD_SHIPPING
    AU01Character* Local=nullptr;AU01Character* Remote=nullptr;
    for(TActorIterator<AU01Character> It(GetWorld());It;++It)
    {
        if(It->IsA<AU03Monster>())continue;
        if(It->IsLocallyControlled())Local=*It;
        else Remote=*It;
    }
    const double Now=GetWorld()->GetTimeSeconds();
    if(Local && Now<ClientStrafeUntil && ClientStrafeDirY!=0.)
    {
        Local->SetControlLocked(false);
        Local->AddMovementInput(FVector(0.,ClientStrafeDirY,0.),1.f);
    }
    FString File,Command;
    if(!FParse::Value(FCommandLine::Get(),TEXT("U06ClientCmdFile="),File)||!FFileHelper::LoadFileToString(Command,*File)||Command==LastClientCommand)return;
    LastClientCommand=Command;
    TArray<FString> A;Command.ParseIntoArrayWS(A);if(A.Num()<2||!Local)return;
    const FString Mode=A[1];
    Local->SetControlLocked(false);
    Local->Combat->SetControlPlaying(true);
    if(Mode==TEXT("strafe")&&A.Num()>=4)
    {
        ClientStrafeDirY=FCString::Atod(*A[2]);
        ClientStrafeUntil=Now+FCString::Atod(*A[3]);
    }
    else if(Mode==TEXT("dodge")&&A.Num()>=4)
    {
        const double DX=FCString::Atod(*A[2]),DY=FCString::Atod(*A[3]);
        const double Yaw=A.Num()>=5?FCString::Atod(*A[4]):Local->GetActorRotation().Yaw;
        Local->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::Dodge,++ClientCmdSeq,Now,Yaw,FVector2D(DX,DY));
    }
    else if(Mode==TEXT("aim")&&A.Num()>=3)
    {
        const bool On=FCString::Atoi(*A[2])!=0;
        Local->Combat->SubmitAimIntent(On,++ClientCmdSeq,Now,Local->GetActorRotation().Yaw);
    }
    else if(Mode==TEXT("reload"))
    {
        Local->Combat->SubmitReloadIntent(++ClientCmdSeq,Now,Local->GetActorRotation().Yaw);
    }
    else if((Mode==TEXT("shoot-basic")||Mode==TEXT("shoot-snipe"))&&Remote)
    {
        const double LeadSec=A.Num()>=3?FCString::Atod(*A[2]):0.;
        const FVector Muzzle=Local->GetActorLocation()+FVector(0.,0.,39.); // Feet + 135 == CapsuleCenter(96) + 39
        const FVector Vel=Remote->GetReplicatedMovement().LinearVelocity;
        const FVector AimPt=Remote->GetActorLocation()+FVector(0.,0.,-26.)+Vel*LeadSec;
        const FRotator AimRot=(AimPt-Muzzle).Rotation();
        if(auto* PC=Cast<APlayerController>(Local->GetController()))PC->SetControlRotation(AimRot);
        if(Mode==TEXT("shoot-basic"))
            Local->Combat->SubmitAttackWithPitchIntent(++ClientCmdSeq,Now,AimRot.Yaw,AimRot.Pitch);
        else
            Local->Combat->SubmitSkillSlotIntent(0,++ClientCmdSeq,Now,AimRot.Yaw,AimRot.Pitch);
        auto J=MakeShared<FJsonObject>();
        J->SetStringField(TEXT("mode"),Mode);J->SetNumberField(TEXT("seq"),double(ClientCmdSeq));
        J->SetNumberField(TEXT("leadSec"),LeadSec);J->SetNumberField(TEXT("localTime"),Now);
        J->SetNumberField(TEXT("aimYaw"),AimRot.Yaw);J->SetNumberField(TEXT("aimPitch"),AimRot.Pitch);
        J->SetStringField(TEXT("localPos"),Local->GetActorLocation().ToString());
        J->SetStringField(TEXT("observedTargetPos"),Remote->GetActorLocation().ToString());
        J->SetStringField(TEXT("observedTargetVel"),Vel.ToString());
        if(Local->GetPlayerState())J->SetNumberField(TEXT("pingMs"),double(Local->GetPlayerState()->GetPingInMilliseconds()));
        UE_LOG(LogU02Network,Display,TEXT("U06_CLIENT_SHOT %s"),*Json(J));
    }
    else if(Mode==TEXT("sparring-switch")&&A.Num()>=4)
    {
        const auto Prof=FCString::Atoi(*A[2])==1?AnimeMMORPG::U06::EProfession::CoXa:AnimeMMORPG::U06::EProfession::KiemVu;
        const auto Spec=static_cast<AnimeMMORPG::U06::ESpecTag>(FMath::Clamp(FCString::Atoi(*A[3]),0,2));
        const auto Slots=Prof==AnimeMMORPG::U06::EProfession::CoXa?AnimeMMORPG::U06::DefaultCoXaSlots(Spec):AnimeMMORPG::U06::DefaultKiemVuSlots(Spec);
        TArray<uint32> Codes;for(const auto& Id:Slots)Codes.Add(Id.Code);
        Local->Combat->RequestBuildSwitch(Prof,Spec,Codes);
    }
    else if(Mode==TEXT("sparring-skill")&&A.Num()>=3&&Remote)
    {
        const uint8 Slot=uint8(FMath::Clamp(FCString::Atoi(*A[2]),0,7));
        const FVector Muzzle=Local->GetActorLocation()+FVector(0.,0.,39.);
        const FVector AimPt=Remote->GetActorLocation()+FVector(0.,0.,-26.);
        const FRotator AimRot=(AimPt-Muzzle).Rotation();
        if(auto* PC=Cast<APlayerController>(Local->GetController()))PC->SetControlRotation(AimRot);
        Local->Combat->SubmitSkillSlotIntent(Slot,++ClientCmdSeq,Now,AimRot.Yaw,AimRot.Pitch);
    }
#endif
}

void AU01PlayerController::U02NetProbe(const FString& Kind)
{if(auto* C=Cast<AU01Character>(GetPawn()))C->Combat->SendNetworkFixtureProbe(Kind);}
