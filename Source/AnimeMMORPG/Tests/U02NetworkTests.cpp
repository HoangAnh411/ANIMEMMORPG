#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U02/U02NetworkState.h"
#include "U02/U02CollisionLab.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U02/U02LabDummy.h"
#include "U02/U02VitalComponent.h"
#include "U01/U01Character.h"
#include "Components/BoxComponent.h"
#include "AIController.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include <limits>
struct FU02FTestAccess
{
    static void EnqueueE(UU02CombatComponent* C,uint64 Sequence,FGuid Pawn,uint64 Life)
    {
        C->ReceiveIntent(AnimeMMORPG::U03::ECommand::E,Sequence,0,0,Pawn,Life);
    }
    static uint64 Watermark(const UU02CombatComponent* C){return C->AdmissionWatermark;}
    static int32 QueueSize(const UU02CombatComponent* C){return C->QueuedIntents.Num();}
    static double ModelTime(const UU02CombatComponent* C){return C->Model->Time();}
    static void Aim(UU02CombatComponent* C,FGuid Id,uint64 Life,uint64 Action,double Yaw){C->ServerAim_Implementation(Yaw,Id,Life,Action);C->GetWorld()->GetSubsystem<UU02CollisionWorld>()->DrainAt(C->GetWorld()->GetTimeSeconds());}
    static void Attack(UU02CombatComponent* C,uint64 Seq,FGuid Id,uint64 Life,double Yaw=0){C->ServerAttack_Implementation(Seq,0,Yaw,Id,Life);C->GetWorld()->GetSubsystem<UU02CollisionWorld>()->DrainAt(C->GetWorld()->GetTimeSeconds());}
};
namespace {
constexpr auto U02FFlags=EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter;
struct FW:FTestWorldWrapper
{
 AU01Character* C=nullptr;
 FW(){CreateTestWorld(EWorldType::Game);auto* W=GetTestWorld();W->GetWorldSettings()->DefaultGameMode=AGameModeBase::StaticClass();auto* F=W->SpawnActor<AActor>();auto* S=NewObject<UBoxComponent>(F);F->SetRootComponent(S);S->SetBoxExtent(FVector(10000,10000,50));S->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);S->SetCollisionResponseToAllChannels(ECR_Block);F->SetActorLocation(FVector(0,0,-50));S->RegisterComponent();C=W->SpawnActor<AU01Character>(FVector(0,0,110),FRotator::ZeroRotator);W->SpawnActor<AAIController>()->Possess(C);BeginPlayInTestWorld();for(int I=0;I<30;++I)TickTestWorld(1.f/60);}
 void Finish(){for(int I=0;I<30;++I)TickTestWorld(1.f/60);}
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU02FLife,"AnimeMMORPG.U02.F.CommandLifeAndDuplicateAdmission",U02FFlags)
bool FU02FLife::RunTest(const FString&)
{
 FW W;auto* C=W.C->Combat.Get();const auto Id=W.C->NetworkPawnId;FU02FTestAccess::Attack(C,1,Id,1);TestEqual(TEXT("Own life accepted"),C->AcceptedCount,uint64(1));W.Finish();FU02FTestAccess::Attack(C,1,Id,1);TestEqual(TEXT("Duplicate rejected after finish"),C->AcceptedCount,uint64(1));C->ResetLabCombat();FU02FTestAccess::Attack(C,2,Id,1);FU02FTestAccess::Attack(C,2,FGuid::NewGuid(),2);TestEqual(TEXT("Old life and wrong subject rejected"),C->AcceptedCount,uint64(1));FU02FTestAccess::Attack(C,2,Id,2,std::numeric_limits<double>::quiet_NaN());TestEqual(TEXT("Nonfinite rejected"),C->AcceptedCount,uint64(1));FU02FTestAccess::Attack(C,3,Id,2);TestEqual(TEXT("Valid new command after rejection accepted"),C->AcceptedCount,uint64(2));const uint64 Action=C->GetCombatSnapshot().ActionSequence;FU02FTestAccess::Aim(C,Id,1,Action,90);FU02FTestAccess::Aim(C,Id,2,Action+1,90);TestEqual(TEXT("Old life/action aim cannot retarget new startup"),C->GetCombatSnapshot().AimYawDegrees,0.);FU02FTestAccess::Aim(C,Id,2,Action,45);TestEqual(TEXT("Current action aim allowed"),C->GetCombatSnapshot().AimYawDegrees,45.);W.ForwardErrorMessages(this);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU05LowerSequence,
    "AnimeMMORPG.U05.U07.AuthorityLowerSequence",U02FFlags)
bool FU05LowerSequence::RunTest(const FString&)
{
    using namespace AnimeMMORPG::U03;
    FW Fixture;
    auto* World=Fixture.GetTestWorld();
    auto* Combat=Fixture.C->Combat.Get();
    auto* Collision=World->GetSubsystem<UU02CollisionWorld>();
    const FGuid Pawn=Fixture.C->NetworkPawnId;
    const uint64 Life=Combat->GetCombatSnapshot().LifeGeneration;
    const auto Report=[&](const TCHAR* Stage,uint64 Sequence)
    {
        const auto& State=Combat->GetCombatSnapshot();
        const auto& Admission=Combat->GetAdmission();
        AddInfo(FString::Printf(
            TEXT("LowerSequence stage=%s pawn=%s life=%llu sequence=%llu modelTime=%.9f watermark=%llu admission=%u revision=%llu action=%llu pending=%llu energy=%.6f eReady=%.9f queue=%d accepted=%llu rejected=%llu phase=%u"),
            Stage,*Pawn.ToString(),State.LifeGeneration,Sequence,FU02FTestAccess::ModelTime(Combat),
            FU02FTestAccess::Watermark(Combat),uint32(Admission.Admission),uint64(Admission.Revision),
            State.ActionSequence,Admission.PendingCommand,State.Energy,State.EReadyAt,
            FU02FTestAccess::QueueSize(Combat),Combat->AcceptedCount,Combat->RejectedCount,uint32(State.Phase)));
    };
    for (const uint64 Sequence : {1ull,3ull,2ull,4ull})
    {
        const bool Lower=Sequence==2;
        const auto Before=Combat->GetCombatSnapshot();
        const auto BeforeAdmission=Combat->GetAdmission();
        const uint64 BeforeAccepted=Combat->AcceptedCount;
        const uint64 BeforeRejected=Combat->RejectedCount;
        TestTrue(TEXT("Same pawn, same life and ready for E"),
            Before.PawnId==Pawn && Before.LifeGeneration==Life && Before.Energy>=25 &&
            Before.EReadyAt<=World->GetTimeSeconds() && !Before.bLocked && BeforeAdmission.PendingCommand==0);
        Report(TEXT("before"),Sequence);
        FU02FTestAccess::EnqueueE(Combat,Sequence,Pawn,Life);
        TestEqual(TEXT("Received exactly one queued intent"),FU02FTestAccess::QueueSize(Combat),1);
        Report(TEXT("received"),Sequence);
        Collision->DrainAt(World->GetTimeSeconds());
        const auto After=Combat->GetCombatSnapshot();
        const auto Admission=Combat->GetAdmission();
        Report(TEXT("after"),Sequence);
        TestEqual(TEXT("Drain consumes received queue"),FU02FTestAccess::QueueSize(Combat),0);
        TestEqual(TEXT("Decision identifies command"),Admission.Command,Sequence);
        TestEqual(TEXT("Decision increments revision"),Admission.Revision,BeforeAdmission.Revision+1);
        TestEqual(TEXT("Authority decision"),Admission.Admission,uint8(Lower?EAdmission::Stale:EAdmission::Accepted));
        TestEqual(TEXT("Actual admission watermark"),FU02FTestAccess::Watermark(Combat),Lower?uint64(3):Sequence);
        TestEqual(TEXT("No pending command"),Admission.PendingCommand,uint64(0));
        TestEqual(TEXT("Action changes only for accepted E"),After.ActionSequence,Before.ActionSequence+uint64(!Lower));
        TestEqual(TEXT("Accepted counter"),Combat->AcceptedCount,BeforeAccepted+uint64(!Lower));
        TestEqual(TEXT("Rejected counter"),Combat->RejectedCount,BeforeRejected+uint64(Lower));
        TestTrue(TEXT("Only accepted E consumes energy"),FMath::IsNearlyEqual(After.Energy,Before.Energy-(Lower?0:25),0.001));
        if (Lower)
        {
            TestEqual(TEXT("Stale E leaves cooldown intact"),After.EReadyAt,Before.EReadyAt);
            for(int32 Tick=0;Tick<18;++Tick)Fixture.TickTestWorld(1.f/60);
            Report(TEXT("after-pending-window"),Sequence);
            TestEqual(TEXT("No delayed action"),Combat->GetCombatSnapshot().ActionSequence,Before.ActionSequence);
            TestEqual(TEXT("No delayed pending"),Combat->GetAdmission().PendingCommand,uint64(0));
            TestEqual(TEXT("No delayed watermark change"),FU02FTestAccess::Watermark(Combat),uint64(3));
            TestTrue(TEXT("No delayed energy spend"),Combat->GetCombatSnapshot().Energy>=After.Energy);
        }
        else if(Sequence!=4)
        {
            for(int32 Tick=0;Tick<390;++Tick)Fixture.TickTestWorld(1.f/60);
            Report(TEXT("ready-again"),Sequence);
        }
    }
    Fixture.ForwardErrorMessages(this);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU02FResult,"AnimeMMORPG.U02.F.AuthoritativeResultHistoryAndReplicationSchema",U02FFlags)
bool FU02FResult::RunTest(const FString&)
{
 FW W;auto* S=W.GetTestWorld()->SpawnActor<AU02NetworkState>();auto* D=W.GetTestWorld()->SpawnActor<AU02LabDummy>(FVector(500,0,0),FRotator::ZeroRotator);TestTrue(TEXT("Dummy replicates with server identity"),D->GetIsReplicated()&&D->NetworkPawnId.IsValid());TestTrue(TEXT("Vital replicated component"),D->Vital->GetIsReplicated());UU02CollisionWorld::FConfirmedDamage R;R.Hit.Id.Action={{W.C->NetworkPawnId,1},1};R.Hit.Id.Target={D->NetworkPawnId,1};R.Result.Damage=60;R.Result.AfterHP=540;
 for(int I=0;I<70;++I){R.Hit.Id.Action.Sequence=I+1;S->Confirm(R);}TestEqual(TEXT("Bounded result history"),S->Results.Num(),64);TestEqual(TEXT("Stable server serial"),S->Results.Last().Serial,uint64(70));TestEqual(TEXT("Event publication never applies damage"),D->Vital->GetSnapshot().HP,600);
 const auto* F=UU02CombatComponent::StaticClass()->FindFunctionByName(TEXT("ServerAttack"));TestNotNull(TEXT("RPC exists"),F);if(F){TestTrue(TEXT("Server reliable RPC"),F->HasAllFunctionFlags(FUNC_NetServer|FUNC_NetReliable));TestNull(TEXT("Client cannot declare damage"),F->FindPropertyByName(TEXT("Damage")));TestNull(TEXT("Client cannot declare HP"),F->FindPropertyByName(TEXT("HP")));TestNotNull(TEXT("Expected life on wire"),F->FindPropertyByName(TEXT("Life")));}W.ForwardErrorMessages(this);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU02FFloor,"AnimeMMORPG.U02.F.NetworkLabStaticFloorAttachment",U02FFlags)
bool FU02FFloor::RunTest(const FString&)
{
 FW W;auto* World=W.GetTestWorld();auto* Package=World->GetOutermost();const FString Name=Package->GetName();Package->Rename(TEXT("/Temp/U02F_L_NetworkLab"),nullptr,REN_DontCreateRedirectors);auto* Lab=World->SpawnActor<AU02CollisionLab>(FVector(0,-6000,0),FRotator::ZeroRotator);TArray<UBoxComponent*> Boxes;Lab->GetComponents(Boxes);TestEqual(TEXT("Four floors plus four wall blocks"),Boxes.Num(),8);bool Floor=false;for(auto* B:Boxes){TestTrue(TEXT("Static collider stays attached to map root"),B->GetAttachParent()==Lab->GetRootComponent());if(B->GetFName()==TEXT("CombatBox_300_0_-50")){Floor=true;TestTrue(TEXT("Floor includes map actor transform"),B->GetComponentLocation().Equals(FVector(300,-6000,-50),.01));}}TestTrue(TEXT("Registered stable floor"),Floor);for(TActorIterator<AU02LabDummy> It(World);It;++It)It->Vital->AddFixtureShield(1,40,100,0);World->GetSubsystem<UU02CollisionWorld>()->ResetLabDummies();int Dummies=0;for(TActorIterator<AU02LabDummy> It(World);It;++It){++Dummies;TestEqual(TEXT("Network lab reset changes life"),It->LifeGeneration,uint64(2));TestEqual(TEXT("Network lab reset clears shield"),It->Vital->GetSnapshot().Shield,0);}TestEqual(TEXT("Only server spawns five dummies"),Dummies,5);Package->Rename(*Name,nullptr,REN_DontCreateRedirectors);W.ForwardErrorMessages(this);return true;
}
#endif
