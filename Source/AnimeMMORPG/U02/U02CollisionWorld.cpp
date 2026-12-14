#include "U02CollisionWorld.h"
#include "U06/U06CombatGeometry.h"
#include "U06/U06SparringArena.h"
#include "U08/U08PvEWorldSubsystem.h"
#include "U09/U09DungeonWorldSubsystem.h"
#include "U09/U09DungeonBoss.h"
#include "U09/U09PvPMatchSubsystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "U04/U04BFPSFixture.h"
#include "U03/U03Encounter.h"
#include "U02NetworkState.h"
#include "U02CombatComponent.h"
#include "U02VitalComponent.h"
#include "U02LabDummy.h"
#include "EngineUtils.h"
#include "U02HurtboxComponent.h"
#include "U01/U01Character.h"
#include "U03/U03DodgeCollision.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Brush.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Interfaces/Interface_CollisionDataProvider.h"
#include "Engine/World.h"
#include "GameFramework/PhysicsVolume.h"
#include "Engine/Engine.h"
#include "UObject/UObjectIterator.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/PlayerController.h"
#include "AIController.h"

DEFINE_LOG_CATEGORY_STATIC(LogU02Collision,Log,All);
using namespace AnimeMMORPG::U02;
namespace
{
FVector Feet(const AU01Character* C) {return C->GetActorLocation()-FVector(0,0,C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());}
}
bool UU02CollisionWorld::DoesSupportWorldType(EWorldType::Type Type) const {return Type==EWorldType::Game||Type==EWorldType::PIE;}
void UU02CollisionWorld::StartDefenseFixture(const FString& Label)
{
#if !UE_BUILD_SHIPPING
    for(TActorIterator<AU03Encounter> E(GetWorld());E;++E)if(!E->GetSnapshot().bClosed)return;
    if(GetWorld()->GetNetMode()==NM_Client)return;
    const TArray<FString> Labels={TEXT("off"),TEXT("block"),TEXT("unparryable"),TEXT("bypass"),TEXT("slow"),TEXT("stun"),TEXT("knockdown"),TEXT("launch"),TEXT("grab"),TEXT("multi"),TEXT("target-attack"),TEXT("target-q"),TEXT("target-e"),TEXT("target-block"),TEXT("target-parry"),TEXT("target-shield"),TEXT("incoming-e")};
    if(!Labels.Contains(Label))return;
    DrainAt(GetWorld()->GetTimeSeconds());
    for(auto& E:DefenseEnemies)if(auto* A=E.Actor.Get()){if(auto* PC=A->GetController())PC->Destroy();A->Destroy();}
    DefenseEnemies.Empty();DefenseFixtureHits.Empty();FixtureInterruptActions.Empty();
    if(Label==TEXT("off"))return;
    TArray<AU01Character*> Targets;for(TActorIterator<AU01Character> It(GetWorld());It;++It)if(Cast<APlayerController>(It->GetController()))Targets.Add(*It);
    for(auto* Target:Targets)for(int32 I=0;I<(Label==TEXT("multi")?2:1);++I)
    {
        const FVector P=Target->GetActorLocation()+Target->GetControlRotation().Vector().GetSafeNormal2D()*150+FVector(0,I?35:0,0);
        FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Enemy=GetWorld()->SpawnActor<AU01Character>(P,(Target->GetActorLocation()-P).Rotation(),Params);
        auto* Controller=GetWorld()->SpawnActor<AAIController>();Controller->bSetControlRotationFromPawnOrientation=false;Controller->Possess(Enemy);Controller->SetControlRotation((Target->GetActorLocation()-P).Rotation());
        if(Label.StartsWith(TEXT("target-")))Enemy->Tags.Add(TEXT("C1_TARGET_FIXTURE"));
        Enemy->Tags.Add(FName(*(TEXT("B2_FIXTURE_")+Label)));DefenseEnemies.Add({Enemy,Target,Label,GetWorld()->GetTimeSeconds()+1.});
    }
    UE_LOG(LogU02Collision,Display,TEXT("U03B2_FIXTURE label=%s start=%.17g duration=1.25 slow=.5 launchImpulse=NONE enemyOnly=1"),*Label,GetWorld()->GetTimeSeconds());
#endif
}
void UU02CollisionWorld::TickDefenseFixture(double Now)
{
#if !UE_BUILD_SHIPPING
    for(auto& E:DefenseEnemies)
    {
        auto* A=E.Actor.Get();auto* Target=E.Target.Get();if(!A||!Target)continue;
        const auto* Current=A->Combat->Model?A->Combat->Model->Current():nullptr;
        const TCHAR* Phase=!Current?TEXT("waiting"):Now<Current->Start+Current->GetDefinition().ActiveStart?TEXT("STARTUP"):Now<Current->Start+Current->GetDefinition().ActiveEnd?TEXT("ACTIVE"):TEXT("recovery");
        DrawDebugString(GetWorld(),A->GetActorLocation()+FVector(0,0,120),TEXT("B2 FIXTURE ")+E.Label+TEXT(" | ")+Phase,nullptr,FColor::White,0,true);
        DrawDebugCapsule(GetWorld(),A->GetActorLocation(),96,42,FQuat::Identity,FColor::White,false,0,0,1.5);
        if(Current)DrawDebugBox(GetWorld(),Feet(A)+FRotator(0,Current->Yaw,0).RotateVector(FVector(100,0,90)),FVector(100,60,90),FRotator(0,Current->Yaw,0).Quaternion(),FColor::Orange,false,0,0,Current->Startup(Now)?1.f:3.f);
        if(Now<E.Next||Target->Vital->GetSnapshot().bDead)continue;
        E.Next=Now+.75;
        if(E.Label==TEXT("target-shield")){A->Vital->AddFixtureShield(100,500,Now+60,Now);continue;}
        if(E.Label==TEXT("target-block")&&A->Combat->Model&&A->Combat->Model->Defense().bGuard)continue;
        if(A->Combat->Model&&A->Combat->Model->Current())continue;
        FDefenseFixtureHit H;H.Duration=1.25;
        H.bParryable=E.Label!=TEXT("unparryable");H.bBlockable=E.Label!=TEXT("bypass")&&E.Label!=TEXT("grab");
        if(E.Label==TEXT("slow"))H.Slow=.5;
        using namespace AnimeMMORPG::U03;
        if(E.Label==TEXT("stun"))H.Hard=EHardCC::Stun;
        if(E.Label==TEXT("knockdown"))H.Hard=EHardCC::Knockdown;
        if(E.Label==TEXT("launch"))H.Hard=EHardCC::Launch;
        if(E.Label==TEXT("grab"))H.Hard=EHardCC::Grab;
        const double Yaw=(Target->GetActorLocation()-A->GetActorLocation()).Rotation().Yaw;
        if(auto* Controller=A->GetController())Controller->SetControlRotation(FRotator(0,Yaw,0));
        ECommand Command=E.Label==TEXT("target-q")?ECommand::Q:E.Label==TEXT("target-e")||E.Label==TEXT("incoming-e")?ECommand::E:E.Label==TEXT("target-block")||E.Label==TEXT("target-parry")?ECommand::Guard:ECommand::Attack;
        if(E.Label==TEXT("target-parry")){A->Combat->SubmitCombatIntent(ECommand::GuardRelease,A->Combat->GetLastCommand()+1,Now,Yaw);DrainAt(Now);}
        A->Combat->SubmitCombatIntent(Command,A->Combat->GetLastCommand()+1,Now,Yaw);
        DrainAt(Now);
        if(const auto* Action=A->Combat->Model->Current())DefenseFixtureHits.Add(Action->Identity,H);
    }
#endif
}
static FAutoConsoleCommandWithWorldAndArgs B2FixtureCommand(TEXT("U03B2Fixture"),TEXT("Labelled enemy fixture: off/block/unparryable/bypass/slow/stun/knockdown/launch/grab/multi; no player defense input."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* W){if(W&&Args.Num()==1)if(auto* C=W->GetSubsystem<UU02CollisionWorld>())C->StartDefenseFixture(Args[0]);}));
void UU02CollisionWorld::Initialize(FSubsystemCollectionBase& C)
{Super::Initialize(C);C1Profile.Enabled=U04C1::Enabled(GetWorld());TickHandle=FWorldDelegates::OnWorldPreActorTick.AddUObject(this,&UU02CollisionWorld::PreActorTick);}
void UU02CollisionWorld::Deinitialize()
{
    FWorldDelegates::OnWorldPreActorTick.Remove(TickHandle);
    for(auto& S:Sources)if(auto* C=S.Component.Get())
    {C->OnActiveInterval.Remove(S.IntervalHandle);if(C->BeforeActionMutation.IsBoundToObject(this))C->BeforeActionMutation.Unbind();}
    EntityWorld.ClearAll();SpawnedEntityWindows.Empty();
    Sources.Empty();Hurts.Empty();Pending.Empty();Super::Deinitialize();
}
void UU02CollisionWorld::PreActorTick(UWorld* W,ELevelTick Type,float Dt)
{
    if(W==GetWorld()&&W->GetNetMode()!=NM_Client&&Type!=LEVELTICK_ViewportsOnly){DrainAt(W->GetTimeSeconds());TickDefenseFixture(W->GetTimeSeconds());DrawSelectedAction();}
}
void UU02CollisionWorld::RegisterCombat(UU02CombatComponent* C)
{
    if(!C->GetOwner()->HasAuthority()||Sources.ContainsByPredicate([&](const FSource& S){return S.Component==C;}))return;
    FSource S;S.Component=C;auto* Pawn=CastChecked<AU01Character>(C->GetOwner());
    const auto Snap=C->GetCombatSnapshot();S.Current.Position=Feet(Pawn);S.Current.Life={Snap.PawnId,Snap.LifeGeneration};TArray<UU02HurtboxComponent*> Boxes;Pawn->GetComponents(Boxes);for(auto* H:Boxes)S.Current.Epoch=FMath::Max(S.Current.Epoch,H->ContinuityEpoch);
    S.Previous=S.Current;
    C->BeforeActionMutation.BindUObject(this,&UU02CollisionWorld::DrainAt);Sources.Add(S);ObserveCombat(C);
}
void UU02CollisionWorld::UnregisterCombat(UU02CombatComponent* C)
{
    const auto S=C->GetCombatSnapshot();MarkDead({S.PawnId,S.LifeGeneration});
    for(auto& R:Sources)if(R.Component==C)C->OnActiveInterval.Remove(R.IntervalHandle);
    Sources.RemoveAll([&](const FSource& R){return R.Component==C;});
}
void UU02CollisionWorld::RegisterHurtbox(UU02HurtboxComponent* H)
{
    const auto Life=H->GetSubject();
    if(!Life.Pawn.IsValid()||!H->StableHurtboxId||Hurts.ContainsByPredicate([&](const FHurt& R)
        {auto* Other=R.Component.Get();return Other&&Other->GetSubject()==Life&&Other->StableHurtboxId==H->StableHurtboxId;}))
    {UE_LOG(LogU02Collision,Error,TEXT("Invalid/duplicate stable hurtbox registration %s"),*H->GetPathName());return;}
    FHurt R;R.Component=H;R.Current={H->GetComponentLocation(),Life,H->ContinuityEpoch,H->GetScaledSphereRadius()};R.Previous=R.Current;R.AvailableFrom=FMath::Max(double(GetWorld()->GetTimeSeconds()),CurrentTime);Hurts.Add(R);Ledger.RegisterLife(Life);
}
void UU02CollisionWorld::UnregisterHurtbox(UU02HurtboxComponent* H)
{
    if(H->GetOwner()->IsActorBeingDestroyed())MarkDead(H->GetSubject());
    Hurts.RemoveAll([&](const FHurt& R){return R.Component==H;});
}
void UU02CollisionWorld::MarkDead(FLifeId Life)
{
    Ledger.MarkDead(Life);
    const double At = SimulationTime >= 0. ? SimulationTime : (GetWorld() ? double(GetWorld()->GetTimeSeconds()) : 0.);
    EntityWorld.RevokeBySourceLife(Life, At);
    for (auto& S : Sources) if (auto* C = S.Component.Get()) if (C->Model) C->Model->Effects().RemoveAllBySourceLife(Life);
}
void UU02CollisionWorld::RevokeAllForBuildSwitch(const FGuid& PawnId, double At)
{
    EntityWorld.RevokeBySourcePawn(PawnId, At);
    for (auto& S : Sources) if (auto* C = S.Component.Get()) if (C->Model) C->Model->Effects().RemoveAllBySourcePawn(PawnId);
    for (auto It = SpawnedEntityWindows.CreateIterator(); It; ++It)
        if (It.Key().Source.Pawn == PawnId) It.RemoveCurrent();
}
bool UU02CollisionWorld::EnvironmentLineClear(FVector From,FVector To) const
{
    FBox Segment(ForceInit);Segment+=From;Segment+=To;
    for(const auto& E:Environment)if(E.Bounds.Intersect(Segment))
    {
        if(!E.bSupported)return false;
        if(E.Bounds.IsInsideOrOn(From)&&InsideClosedPolyhedron(From,MakeArrayView(Triangles.GetData()+E.FirstTriangle,E.TriangleCount)))return false;
    }
    for(const auto& T:Triangles)if(SegmentTriangleClosed(From,To,T))return false;
    return true;
}
void UU02CollisionWorld::RebaseResetSubject(AActor* Subject)
{
    if(!Subject||!Subject->HasAuthority())return;
    // Reset is a known boundary, not an unknown swept path. Establish the new
    // life baseline now so a first NEW action can span its entire active next step.
    for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->GetOwner()==Subject)
    {
        auto* Pawn=CastChecked<AU01Character>(Subject);const auto Snap=C->GetCombatSnapshot();
        S.Current.Position=Feet(Pawn);S.Current.Life={Snap.PawnId,Snap.LifeGeneration};S.Current.Epoch=0;
        TArray<UU02HurtboxComponent*> Boxes;Pawn->GetComponents(Boxes);for(auto* H:Boxes)S.Current.Epoch=FMath::Max(S.Current.Epoch,H->ContinuityEpoch);
        S.Previous=S.Current;Ledger.RegisterLife(S.Current.Life);
    }
    for(auto& H:Hurts)if(auto* C=H.Component.Get())if(C->GetOwner()==Subject)
    {
        H.Current={C->GetComponentLocation(),C->GetSubject(),C->ContinuityEpoch,C->GetScaledSphereRadius()};H.Previous=H.Current;H.AvailableFrom=FMath::Max(double(GetWorld()->GetTimeSeconds()),CurrentTime);Ledger.RegisterLife(H.Current.Life);
    }
}
void UU02CollisionWorld::ObserveCombat(UU02CombatComponent* C)
{
    const auto S=C->GetCombatSnapshot();FLifeId Life{S.PawnId,S.LifeGeneration};Ledger.RegisterLife(Life);
    if(S.ActionSequence)
    {
        FActionId Id{Life,S.ActionSequence};Ledger.RegisterAction(Id,S.StartSeconds+S.ActiveStart,S.StartSeconds+S.ActiveEnd);
        if(S.Phase==uint8(EPhase::Cancelled))Ledger.InvalidateAction(Id,S.ServerSeconds);
    }
}
void UU02CollisionWorld::Capture(double Now)
{
    PreviousTime=CurrentTime<0?Now:CurrentTime;CurrentTime=Now;
    for(auto& S:Sources)if(auto* C=S.Component.Get())
    {
        S.Previous=S.Current;auto* Pawn=CastChecked<AU01Character>(C->GetOwner());const auto Snap=C->GetCombatSnapshot();
        S.Current.Position=Feet(Pawn);S.Current.Life={Snap.PawnId,Snap.LifeGeneration};
        // Teleport propagation is recorded by the character's root-attached hurtboxes.
        TArray<UU02HurtboxComponent*> Boxes;Pawn->GetComponents(Boxes);uint64 Epoch=0;for(auto* H:Boxes)Epoch=FMath::Max(Epoch,H->ContinuityEpoch);S.Current.Epoch=Epoch;
        Ledger.RegisterLife(S.Current.Life);
    }
    for(auto& R:Hurts)if(auto* H=R.Component.Get())
    {R.Previous=R.Current;R.Current={H->GetComponentLocation(),H->GetSubject(),H->ContinuityEpoch,H->GetScaledSphereRadius()};if(!(R.Previous.Life==R.Current.Life))R.AvailableFrom=Now;Ledger.RegisterLife(R.Current.Life);}
    CaptureEnvironment();
}
void UU02CollisionWorld::CaptureEnvironment()
{
    const auto PreviousEnvironment=Environment;const auto PreviousTriangles=Triangles;
    Environment.Empty();Triangles.Empty();IgnoredObstructionComponents.Empty();UnsupportedObstructions=0;
    for(TObjectIterator<UPrimitiveComponent> It;It;++It)
    {
        auto* P=*It;if(P->GetWorld()!=GetWorld()||!P->IsRegistered()||!P->IsQueryCollisionEnabled()||!P->GetOwner())continue;
        // Trigger/physics volumes and pawn bodies are not solid environment. New trace
        // channels can inherit Block even where their existing Pawn response is overlap.
        if(P->GetOwner()==GetWorld()->GetDefaultBrush()||P->GetOwner()->IsEditorOnly()||Cast<APawn>(P->GetOwner())||Cast<APhysicsVolume>(P->GetOwner())||Cast<UU02HurtboxComponent>(P)||P->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block)
        {IgnoredObstructionComponents.Add(P);continue;}
        if(P->GetCollisionResponseToChannel(ECC_GameTraceChannel2)!=ECR_Block)continue;
        auto* PhysicsBody=P->GetBodyInstance();
        if(!PhysicsBody||!PhysicsBody->IsValidBodyInstance())
        {IgnoredObstructionComponents.Add(P);continue;} // render/debug components have bounds but no query shape
        FEnvironment E;E.Component=P;E.Bounds=P->Bounds.GetBox();int Before=Triangles.Num();
        if(auto* Box=Cast<UBoxComponent>(P))AddBoxTriangles(Box->GetComponentTransform(),Box->GetUnscaledBoxExtent(),Triangles);
        else
        {
            auto* Mesh=Cast<UStaticMeshComponent>(P);
            if(auto* Body=P->GetBodySetup())
            {
                if(Body->CollisionTraceFlag!=CTF_UseComplexAsSimple)
                {
                    for(const auto& B:Body->AggGeom.BoxElems)AddBoxTriangles(B.GetTransform()*P->GetComponentTransform(),FVector(B.X,B.Y,B.Z)*.5,Triangles);
                    for(const auto& C:Body->AggGeom.ConvexElems)for(int I=0;I+2<C.IndexData.Num();I+=3)
                    {
                        const FTransform X=C.GetTransform()*P->GetComponentTransform();
                        Triangles.Add({X.TransformPosition(C.VertexData[C.IndexData[I]]),X.TransformPosition(C.VertexData[C.IndexData[I+1]]),X.TransformPosition(C.VertexData[C.IndexData[I+2]])});
                    }
                    E.bSupported=Body->AggGeom.SphereElems.IsEmpty()&&Body->AggGeom.SphylElems.IsEmpty()&&Body->AggGeom.TaperedCapsuleElems.IsEmpty();
                }
                if(Triangles.Num()==Before&&Mesh&&Mesh->GetStaticMesh())
                {
                    FTriMeshCollisionData Data;
                    if(Mesh->GetStaticMesh()->GetPhysicsTriMeshData(&Data,true))for(const auto& T:Data.Indices)
                        Triangles.Add({P->GetComponentTransform().TransformPosition(FVector(Data.Vertices[T.v0])),P->GetComponentTransform().TransformPosition(FVector(Data.Vertices[T.v1])),P->GetComponentTransform().TransformPosition(FVector(Data.Vertices[T.v2]))});
                }
            }
        }
        E.FirstTriangle=Before;E.TriangleCount=Triangles.Num()-Before;
        E.bSupported&=E.TriangleCount>0;Environment.Add(E);if(!E.bSupported)
        {
            ++UnsupportedObstructions;
            if(FParse::Param(FCommandLine::Get(),TEXT("U02Trace")))UE_LOG(LogU02Collision,Display,TEXT("U02D_UNSUPPORTED component=%s class=%s ownerClass=%s bounds=%s"),*P->GetPathName(),*P->GetClass()->GetName(),*P->GetOwner()->GetClass()->GetName(),*E.Bounds.ToString());
        }
    }
    bool Changed=PreviousEnvironment.Num()!=Environment.Num()||PreviousTriangles.Num()!=Triangles.Num();
    if(!Changed)for(int32 I=0;I<Environment.Num();++I)
        Changed|=PreviousEnvironment[I].Component!=Environment[I].Component||PreviousEnvironment[I].Bounds.Min!=Environment[I].Bounds.Min||PreviousEnvironment[I].Bounds.Max!=Environment[I].Bounds.Max;
    if(!Changed)for(int32 I=0;I<Triangles.Num();++I)Changed|=PreviousTriangles[I].A!=Triangles[I].A||PreviousTriangles[I].B!=Triangles[I].B||PreviousTriangles[I].C!=Triangles[I].C;
    if(Changed)for(auto& S:Sources)if(auto* C=S.Component.Get())C->Character()->GetU01Movement()->InvalidateDodgePath();
}
bool UU02CollisionWorld::Unobstructed(FVector O,FVector C,double R) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE_CONDITIONAL(U04C1_Occlusion,C1Profile.Enabled);
    if(C1Profile.Active)++C1Profile.Occlusion;
    const FVector End=SphereNearest(O,C,R);FBox Segment(ForceInit);Segment+=O;Segment+=End;
    for(const auto& E:Environment)
    {
        if(!E.Bounds.Intersect(Segment))continue;
        if(!E.bSupported)return false; // authoring diagnostic, never silently allow an unknown solid
        if(auto* P=E.Component.Get()) { FVector Closest;const float D=P->GetClosestPointOnCollision(O,Closest);if(D==0)return false; }
        // Complex triangle collision may not expose signed containment via Chaos.
        if(E.Bounds.IsInsideOrOn(O)&&InsideClosedPolyhedron(O,MakeArrayView(Triangles.GetData()+E.FirstTriangle,E.TriangleCount)))return false;
    }
    for(const auto& T:Triangles)if(SegmentTriangleClosed(O,End,T))return false;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(U02Wall),false);
    for(const auto& Weak:IgnoredObstructionComponents)if(auto* Cmp=Weak.Get())Params.AddIgnoredComponent(Cmp);
    return !GetWorld()->LineTraceTestByChannel(O,End,ECC_GameTraceChannel2,Params);
}
void UU02CollisionWorld::CollectHitCandidates(const FPending& P,TArray<FHitCandidate>& Out)
{
    TRACE_CPUPROFILER_EVENT_SCOPE_CONDITIONAL(U04C1_CollectCandidates,this->C1Profile.Enabled);
    if(this->C1Profile.Active)++this->C1Profile.Intervals;
    const auto* Source=Sources.FindByPredicate([&](const FSource& S){return S.Component==P.Component;});if(!Source)return;
    for(const auto& H:Hurts)
    {
        if(this->C1Profile.Active)++this->C1Profile.Visits;
        auto* Shape=H.Component.Get();if(!Shape||!Shape->IsQueryCollisionEnabled()||Shape->GetOwner()->IsActorBeingDestroyed()||H.Current.Life.Pawn==P.Action.Source.Pawn)continue;
        const bool EncounterPair=AU03Encounter::ForSubject(P.Component->GetOwner())||AU03Encounter::ForSubject(Shape->GetOwner());
        if(EncounterPair&&!AU03Encounter::CanDamage(P.Component->GetOwner(),Shape->GetOwner()))continue;
        const bool SparringPair=!EncounterPair&&(AU06SparringArena::ForSubject(P.Component->GetOwner())||AU06SparringArena::ForSubject(Shape->GetOwner()));
        if(SparringPair&&!AU06SparringArena::CanDamage(P.Component->GetOwner(),Shape->GetOwner()))continue;
        const bool PvPPair=!EncounterPair&&!SparringPair&&(UU09PvPMatchSubsystem::ForSubject(P.Component->GetOwner())||UU09PvPMatchSubsystem::ForSubject(Shape->GetOwner()));
        if(PvPPair&&!UU09PvPMatchSubsystem::CanDamage(P.Component->GetOwner(),Shape->GetOwner()))continue;
        const bool DungeonPair=!EncounterPair&&!SparringPair&&!PvPPair&&(UU09DungeonWorldSubsystem::ForSubject(P.Component->GetOwner())||UU09DungeonWorldSubsystem::ForSubject(Shape->GetOwner()));
        if(DungeonPair&&!UU09DungeonWorldSubsystem::CanDamage(P.Component->GetOwner(),Shape->GetOwner()))continue;
        const bool PvEPair=!EncounterPair&&!SparringPair&&!PvPPair&&!DungeonPair&&(UU08PvEWorldSubsystem::ForSubject(P.Component->GetOwner())||UU08PvEWorldSubsystem::ForSubject(Shape->GetOwner()));
        if(PvEPair&&!UU08PvEWorldSubsystem::CanDamage(P.Component->GetOwner(),Shape->GetOwner()))continue;
        if(!EncounterPair&&!SparringPair&&!PvPPair&&!DungeonPair&&!PvEPair&&Cast<AU01Character>(Shape->GetOwner())&&!bCharacterFixtureTargets && !DefenseEnemies.ContainsByPredicate([&](const FDefenseEnemy& E){return (E.Actor.Get()==P.Component->GetOwner()&&E.Target.Get()==Shape->GetOwner())||(E.Actor.Get()==Shape->GetOwner()&&E.Target.Get()==P.Component->GetOwner());}))continue;
        if(H.AvailableFrom>P.Slice.EndSeconds)continue;
        const bool Continuous=Source->Previous.Life==Source->Current.Life&&Source->Previous.Epoch==Source->Current.Epoch
            &&H.Previous.Life==H.Current.Life&&H.Previous.Epoch==H.Current.Epoch&&H.Previous.Radius==H.Current.Radius;
        if(FParse::Param(FCommandLine::Get(),TEXT("U02Trace")))UE_LOG(LogU02Collision,Display,TEXT("U02D_SPAN source=%s target=%s hurtbox=%u continuous=%d epochs=%llu/%llu targetEpochs=%llu/%llu radius=%.17g/%.17g feet=%s target=%s"),*P.Action.Source.Pawn.ToString(),*H.Current.Life.Pawn.ToString(),Shape->StableHurtboxId,Continuous,Source->Previous.Epoch,Source->Current.Epoch,H.Previous.Epoch,H.Current.Epoch,H.Previous.Radius,H.Current.Radius,*Source->Current.Position.ToString(),*H.Current.Position.ToString());
        const double Begin=FMath::Max(P.Slice.BeginSeconds,H.AvailableFrom),End=P.Slice.EndSeconds;
        if(Begin>End)continue;
        double A=0,B=1;
        auto Sample=[&](FVector Previous,FVector Current,double At)
        {return FMath::Lerp(Previous,Current,CurrentTime>PreviousTime?(At-PreviousTime)/(CurrentTime-PreviousTime):1.);};
        FVector F0=Sample(Source->Previous.Position,Source->Current.Position,Begin),F1=Sample(Source->Previous.Position,Source->Current.Position,End);
        FVector C0=Sample(H.Previous.Position,H.Current.Position,Begin),C1=Sample(H.Previous.Position,H.Current.Position,End);
        auto Planned=[&](AU01Character* Pawn,FVector Relative,FVector& P0,FVector& P1)
        {
            if(!Pawn)return;auto* M=Pawn->GetU01Movement();if(!M->HasDodgePlan())return;
            P0=M->DodgePositionAt(Begin)+Relative;
            P1=M->DodgePositionAt(End)+Relative;
        };
        auto* SourcePawn=Cast<AU01Character>(P.Component->GetOwner());
        Planned(SourcePawn,FVector(0,0,-SourcePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),F0,F1);
        if(auto* TargetPawn=Cast<AU01Character>(Shape->GetOwner()))Planned(TargetPawn,Shape->GetComponentLocation()-TargetPawn->GetActorLocation(),C0,C1);
        if(!Continuous)
        {
            ++Discontinuities;
            // Never reinterpret an old active range as a sweep through a teleport.
            if(CurrentTime<P.Slice.BeginSeconds||CurrentTime>P.Slice.EndSeconds||P.Slice.bEndExclusive)continue;
            A=B=1;F0=F1;C0=C1;
        }
        if(this->C1Profile.Active)++this->C1Profile.Geometry;
        auto Range=[&]()
        {
            TRACE_CPUPROFILER_EVENT_SCOPE_CONDITIONAL(U04C1_Geometry,this->C1Profile.Enabled);
            using namespace AnimeMMORPG::U06;
            if (P.Delivery.Kind == EDeliveryKind::MeleeCone)
                return SphereConeContact(F0, F1, P.Yaw, P.Delivery.RadiusCm, P.Delivery.HalfAngleDeg, P.Delivery.HeightCm, C0, C1, H.Current.Radius, A, B);
            if (P.Delivery.Kind == EDeliveryKind::AoESphere)
                return SphereCylinderContact(F0 + FVector(0,0,90), F1 + FVector(0,0,90), P.Delivery.RadiusCm, P.Delivery.HeightCm * 0.5, C0, C1, H.Current.Radius, A, B);
            const bool bDefaultBox = P.Delivery.HalfExtentsCm.Equals(FVector(100.,60.,90.), 1.e-6) && P.Delivery.CenterFromFeetCm.Equals(FVector(100.,0.,90.), 1.e-6);
            return bDefaultBox
                ? SphereAttackContact(F0, F1, P.Yaw, C0, C1, H.Current.Radius, A, B)
                : SphereBoxContact(F0, F1, P.Yaw, P.Delivery.CenterFromFeetCm, P.Delivery.HalfExtentsCm, C0, C1, H.Current.Radius, A, B);
        }();
        if(!Range.bHit){RecordSelected(P,H.Current.Life,Shape->StableHurtboxId,FMath::Lerp(F0,F1,A),FMath::Lerp(C0,C1,A),H.Current.Radius,P.Slice.BeginSeconds,TEXT("OUTSIDE"));continue;}++Queries;
        const FVector Up(0,0,90);
        auto Valid=[&](double T){return Unobstructed(FMath::Lerp(F0,F1,T)+Up,FMath::Lerp(C0,C1,T),H.Current.Radius);};
        auto Hit=FirstVisible(F0+Up,F1+Up,C0,C1,H.Current.Radius,Range,Triangles,Valid);
        if(FParse::Param(FCommandLine::Get(),TEXT("U02Trace")))UE_LOG(LogU02Collision,Display,
            TEXT("U02D_QUERY world=%s source=%s:%llu action=%llu target=%s:%llu hurtbox=%u prev=%.17g now=%.17g activeBegin=%.17g activeEnd=%.17g alphaBegin=%.17g alphaEnd=%.17g feet0=(%s) feet1=(%s) yaw=%.17g half=100/60/90 originUp=90 target0=(%s) target1=(%s) radius=%.17g visible=%d unsupportedShapes=%u"),
            *GetWorld()->GetPathName(),*P.Action.Source.Pawn.ToString(),P.Action.Source.Generation,P.Action.Sequence,*H.Current.Life.Pawn.ToString(),H.Current.Life.Generation,Shape->StableHurtboxId,
            PreviousTime,CurrentTime,P.Slice.BeginSeconds,P.Slice.EndSeconds,Range.Begin,Range.End,*F0.ToString(),*F1.ToString(),P.Yaw,*C0.ToString(),*C1.ToString(),H.Current.Radius,Hit.IsSet(),UnsupportedObstructions);
        if(!Hit.IsSet())
        {
            ++Blocked;
            RecordSelected(P,H.Current.Life,Shape->StableHurtboxId,FMath::Lerp(F0,F1,Range.Begin),FMath::Lerp(C0,C1,Range.Begin),H.Current.Radius,P.Slice.BeginSeconds,TEXT("BLOCKED"));
            if(!bSelectedDebug&&FParse::Param(FCommandLine::Get(),TEXT("U02Trace")))
            {
                const FVector Foot=FMath::Lerp(F0,F1,Range.Begin),Origin=Foot+Up;
                DrawDebugBox(GetWorld(),AttackCenter(Foot,P.Yaw),FVector(100,60,90),FRotator(0,P.Yaw,0).Quaternion(),FColor::Red,false,.5f);
                DrawDebugLine(GetWorld(),Origin,SphereNearest(Origin,FMath::Lerp(C0,C1,Range.Begin),H.Current.Radius),FColor::Red,false,.5f);
            }
            continue;
        }
        const double T=Hit.GetValue();
        const double Timestamp=T==0?Begin:T==1?End:FMath::Lerp(Begin,End,T);
        if(Timestamp<P.Slice.BeginSeconds||Timestamp>P.Slice.EndSeconds||(P.Slice.bEndExclusive&&Timestamp>=P.Slice.EndSeconds))continue;
        if(this->C1Profile.Active)++this->C1Profile.Candidates;
        Out.Add({{P.Action,H.Current.Life,P.HitIndex,0},Timestamp,Shape->StableHurtboxId,true,true,P.DefinitionId,P.DefinitionVersion,P.RawDamage});
        auto& Candidate=Out.Last();Candidate.ToSource=FMath::Lerp(F0,F1,T)-FMath::Lerp(C0,C1,T);Candidate.ToSource.Z=0;
        Candidate.AttackDirection=FRotator(0,P.Yaw,0).Vector();
        Candidate.bBlockable=P.bBlockable;Candidate.bParryable=P.bParryable;Candidate.bInterrupt=P.bInterrupt;
        Candidate.SkillCode=P.SkillCode;Candidate.EntityId=0;
        if(const auto* Fixture=DefenseFixtureHits.Find(P.Action)){Candidate.bBlockable=Fixture->bBlockable;Candidate.bParryable=Fixture->bParryable;}
        RecordSelected(P,H.Current.Life,Shape->StableHurtboxId,FMath::Lerp(F0,F1,T),FMath::Lerp(C0,C1,T),H.Current.Radius,Timestamp,TEXT("VALID"));
        if(!bSelectedDebug&&FParse::Param(FCommandLine::Get(),TEXT("U02Trace")))
        {
            const FVector FeetNow=FMath::Lerp(F0,F1,T);
            DrawDebugBox(GetWorld(),AttackCenter(FeetNow,P.Yaw),FVector(100,60,90),FRotator(0,P.Yaw,0).Quaternion(),FColor::Cyan,false,.5f);
            DrawDebugLine(GetWorld(),FeetNow+Up,SphereNearest(FeetNow+Up,FMath::Lerp(C0,C1,T),H.Current.Radius),FColor::Green,false,.5f);
        }
    }
}
bool UU02CollisionWorld::ResolveHit(const FHitCandidate& C)
{
    TRACE_CPUPROFILER_EVENT_SCOPE_CONDITIONAL(U04C1_ResolveDedup,C1Profile.Enabled);
    if(C1Profile.Active&&Ledger.HasResolvedHit(C.Id))++C1Profile.Suppressed;
    bool TargetCurrent=false;
    for(const auto& H:Hurts)if(auto* P=H.Component.Get())if(P->GetSubject()==C.Id.Target&&!P->GetOwner()->IsActorBeingDestroyed())TargetCurrent=true;
    UU02VitalComponent* TargetVital=nullptr;UU02VitalComponent* SourceVital=nullptr;
    for(const auto& H:Hurts)if(auto* P=H.Component.Get())if(P->GetSubject()==C.Id.Target)TargetVital=P->GetOwner()->FindComponentByClass<UU02VitalComponent>();
    for(const auto& S:Sources)if(auto* B=S.Component.Get())
    {
        const auto Snap=B->GetCombatSnapshot();if(FLifeId{Snap.PawnId,Snap.LifeGeneration}==C.Id.Action.Source)SourceVital=B->GetOwner()->FindComponentByClass<UU02VitalComponent>();
    }
    if(TargetVital&&SourceVital&&(AU03Encounter::ForSubject(SourceVital->GetOwner())||AU03Encounter::ForSubject(TargetVital->GetOwner()))&&!AU03Encounter::CanDamage(SourceVital->GetOwner(),TargetVital->GetOwner()))return false;
    if(TargetVital&&SourceVital&&(AU06SparringArena::ForSubject(SourceVital->GetOwner())||AU06SparringArena::ForSubject(TargetVital->GetOwner()))&&!AU06SparringArena::CanDamage(SourceVital->GetOwner(),TargetVital->GetOwner()))return false;
    if(TargetVital&&SourceVital&&!AU03Encounter::ForSubject(SourceVital->GetOwner())&&!AU06SparringArena::ForSubject(SourceVital->GetOwner())&&(UU09PvPMatchSubsystem::ForSubject(SourceVital->GetOwner())||UU09PvPMatchSubsystem::ForSubject(TargetVital->GetOwner()))&&!UU09PvPMatchSubsystem::CanDamage(SourceVital->GetOwner(),TargetVital->GetOwner()))return false;
    if(TargetVital&&SourceVital&&!AU03Encounter::ForSubject(SourceVital->GetOwner())&&!AU06SparringArena::ForSubject(SourceVital->GetOwner())&&!UU09PvPMatchSubsystem::ForSubject(SourceVital->GetOwner())&&!UU09PvPMatchSubsystem::ForSubject(TargetVital->GetOwner())&&(UU09DungeonWorldSubsystem::ForSubject(SourceVital->GetOwner())||UU09DungeonWorldSubsystem::ForSubject(TargetVital->GetOwner()))&&!UU09DungeonWorldSubsystem::CanDamage(SourceVital->GetOwner(),TargetVital->GetOwner()))return false;
    if(TargetVital&&SourceVital&&!AU03Encounter::ForSubject(SourceVital->GetOwner())&&!AU06SparringArena::ForSubject(SourceVital->GetOwner())&&!UU09PvPMatchSubsystem::ForSubject(SourceVital->GetOwner())&&!UU09PvPMatchSubsystem::ForSubject(TargetVital->GetOwner())&&!UU09DungeonWorldSubsystem::ForSubject(SourceVital->GetOwner())&&!UU09DungeonWorldSubsystem::ForSubject(TargetVital->GetOwner())&&(UU08PvEWorldSubsystem::ForSubject(SourceVital->GetOwner())||UU08PvEWorldSubsystem::ForSubject(TargetVital->GetOwner()))&&!UU08PvEWorldSubsystem::CanDamage(SourceVital->GetOwner(),TargetVital->GetOwner()))return false;
    if(!TargetCurrent||!TargetVital||!SourceVital||!TargetVital->IsAlive(C.Id.Target)||!SourceVital->IsAlive(C.Id.Action.Source)
        ||!FMath::IsFinite(SourceVital->GetAttackFactor())||SourceVital->GetAttackFactor()<0||!Ledger.ResolveHit(C))return false;
    using namespace AnimeMMORPG::U03;
    UU02CombatComponent* SourceCombat=nullptr;
    for(const auto& S:Sources)if(auto* B=S.Component.Get())
    {
        const auto Snap=B->GetCombatSnapshot();if(FLifeId{Snap.PawnId,Snap.LifeGeneration}==C.Id.Action.Source){SourceCombat=B;break;}
    }
    auto* TargetCombat=TargetVital->GetOwner()->FindComponentByClass<UU02CombatComponent>();
    // Capture U06 hit effects BEFORE OnHitConfirmed possibly destroys the entity.
    TArray<AnimeMMORPG::U06::FEffectSpec> TargetEffects,SelfEffects;
    bool bEntityAimSteady=false;
    if(C.EntityId>0)
    {
        if(!EntityWorld.IsTrapHitAllowed(C.EntityId,C.Id.Target.Pawn,C.TimestampSeconds))return false;
        if(const auto* Ent=EntityWorld.Find(C.EntityId))
        {
            TargetEffects=Ent->OnHitTargetEffects;SelfEffects=Ent->OnHitSelfEffects;
            bEntityAimSteady=Ent->bAimSteadyBonus;
        }
    }
    else if(SourceCombat&&SourceCombat->Model&&SourceCombat->Model->Current()&&SourceCombat->Model->Current()->Identity==C.Id.Action)
    {
        for(const auto& W:SourceCombat->Model->Current()->GetSkillDefinition().Windows)
            if(W.HitIndex==C.Id.HitIndex){TargetEffects=W.OnHitTargetEffects;SelfEffects=W.OnHitSelfEffects;break;}
    }
    EDefense Defense=EDefense::Hit;
    if(TargetCombat && TargetCombat->Model)
    {
        check(TargetCombat->Model->Time()==C.TimestampSeconds);
        Defense=TargetCombat->Model->DefendAtBarrier(C.ToSource,C.AttackDirection,C.bBlockable,C.bParryable);
        if(Defense!=EDefense::Hit){++TargetCombat->Snapshot.DefenseEvent;TargetCombat->Snapshot.DefenseResult=uint8(Defense);TargetCombat->Snapshot.DefenseEventTime=C.TimestampSeconds;}
        if(Defense==EDefense::Parry){++TargetCombat->Snapshot.ParryFeedbackSequence;TargetCombat->Snapshot.ParryFeedbackTime=C.TimestampSeconds;}
    }
    double EffectiveAttack=SourceVital->GetAttackFactor();
    double CritChance=SourceVital->GetBaseCritChance();
    double DefenseBonus=0.;
    if(SourceCombat&&SourceCombat->Model)
    {
        EffectiveAttack*=SourceCombat->Model->Effects().GetAttackMultiplier(C.TimestampSeconds);
        if(bEntityAimSteady)
            EffectiveAttack*=1.10;
        CritChance+=SourceCombat->Model->Effects().GetCritBonus(C.TimestampSeconds);
        SourceCombat->Model->Loadout().MarkHostile(C.TimestampSeconds);
    }
    if(TargetCombat&&TargetCombat->Model)
    {
        DefenseBonus=TargetCombat->Model->Effects().GetDefenseBonus(C.TimestampSeconds);
        TargetCombat->Model->Loadout().MarkHostile(C.TimestampSeconds);
    }
    double Roll=-1;FDamageResult Result;
    if(Defense==EDefense::Parry)
    {Result.bApplied=true;Result.BeforeHP=Result.AfterHP=TargetVital->GetSnapshot().HP;}
    else
    {
        if(const auto* BossTarget=Cast<AU09DungeonBoss>(TargetVital->GetOwner()))
            if(BossTarget->IsExposedAt(C.TimestampSeconds))
                EffectiveAttack*=1.25;
        Roll=FixtureCritRoll>=0?FixtureCritRoll:FMath::Min(double(FMath::FRand()),1.-DBL_EPSILON);++CritRolls;
        TRACE_CPUPROFILER_EVENT_SCOPE_CONDITIONAL(U04C1_ApplyDamage,C1Profile.Enabled);
        Result=TargetVital->ApplyResolvedModified(C,EffectiveAttack,Roll,Defense==EDefense::Block?.30:1.,CritChance,DefenseBonus,SourceVital->GetOwner());
    }
    Result.Defense=uint8(Defense);
    if(!Result.bApplied)return false;
    if(C.EntityId>0)EntityWorld.OnHitConfirmed(C.EntityId,C.Id.Target.Pawn,C.TimestampSeconds);
    DamageResults.Add({C,Result,Roll});
    if(auto* BossTarget=Cast<AU09DungeonBoss>(TargetVital->GetOwner()))
        BossTarget->OnConfirmedHitAuthority(SourceVital->GetOwner(),C,Result,C.TimestampSeconds);

    if(const auto* Pawn=Cast<APawn>(SourceVital->GetOwner()))if(Pawn->IsPlayerControlled()&&Pawn->IsLocallyControlled())HUDTarget=TargetVital->GetOwner();
    Confirmed.Add(C);if(C1Profile.Active)++C1Profile.Confirmed;
    for(auto& D:DebugHurts)if(D.Hit==C.Id&&D.Hurtbox==C.HurtboxId)D.Result=TEXT("CONFIRMED");
    if(!C1Profile.Enabled)
    {
    FString SHA;FParse::Value(FCommandLine::Get(),TEXT("U02SourceSHA="),SHA);
    UE_LOG(LogU02Collision,Display,TEXT("U02D_CONFIRMED sourceSHA=%s world=%s time=%.17g source=%s:%llu action=%llu target=%s:%llu hurtbox=%u damage=%d crit=%d roll=%.17g absorbed=%d hpBefore=%d hpAfter=%d death=%d"),
        *SHA,*GetWorld()->GetPathName(),C.TimestampSeconds,*C.Id.Action.Source.Pawn.ToString(),C.Id.Action.Source.Generation,C.Id.Action.Sequence,*C.Id.Target.Pawn.ToString(),C.Id.Target.Generation,C.HurtboxId,Result.Damage,Result.bCrit,Roll,Result.Absorbed,Result.BeforeHP,Result.AfterHP,Result.bDied);
    FString Order;for(uint64 Id:Result.ShieldOrder)Order+=FString::Printf(TEXT("%llu,"),Id);
    UE_LOG(LogU02Collision,Display,TEXT("U02E_DAMAGE sourceSHA=%s timestamp=%.17g source=%s:%llu action=%llu target=%s:%llu hurtbox=%u raw=%d attack=%.17g roll=%.17g crit=%d damage=%d absorbed=%d hpBefore=%d hpAfter=%d death=%d shieldOrder=%s"),
        *SHA,C.TimestampSeconds,*C.Id.Action.Source.Pawn.ToString(),C.Id.Action.Source.Generation,C.Id.Action.Sequence,*C.Id.Target.Pawn.ToString(),C.Id.Target.Generation,C.HurtboxId,C.RawDamage,SourceVital->GetAttackFactor(),Roll,Result.bCrit,Result.Damage,Result.Absorbed,Result.BeforeHP,Result.AfterHP,Result.bDied,*Order);
    }
    // Native labelled fixture only: effect is attached to a real geometry-confirmed direct hit.
    const auto* InterruptBoss=TargetCombat?Cast<AU09DungeonBoss>(TargetCombat->GetOwner()):nullptr;
    if((C.bInterrupt||FixtureInterruptActions.Contains(C.Id.Action)) && !Result.bDied && Defense==EDefense::Hit && (!InterruptBoss || !InterruptBoss->IsStaggerWindowActive()))
        if(TargetCombat && TargetCombat->Model && (TargetCombat->Model->Current() || TargetCombat->Model->Ammo().bReloading))
        {
            const uint64 Interrupted=TargetCombat->Model->Current()?TargetCombat->Model->Current()->Identity.Sequence:TargetCombat->Model->Ammo().ReloadSequence;
            if(ApplyLifecycle(TargetCombat,C.TimestampSeconds,AnimeMMORPG::U03::ECutoff::Interrupt,false))
            {DamageResults.Last().bInterrupted=true;DamageResults.Last().InterruptedAction=Interrupted;++TargetCombat->Snapshot.InterruptSequence;TargetCombat->Snapshot.InterruptedAction=Interrupted;TargetCombat->Snapshot.InterruptTime=C.TimestampSeconds;
                for(TActorIterator<AU02NetworkState> N(GetWorld());N;++N)N->PresentAuthority(TargetCombat,Interrupted,C.TimestampSeconds,3);}
        }
    if(auto* PvP=GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())
        PvP->RecordConfirmedHitAuthority(SourceVital->GetOwner(),TargetVital->GetOwner(),Result,DamageResults.Last().bInterrupted);
    if(!Result.bDied && Defense==EDefense::Hit && TargetCombat && TargetCombat->Model)
    {
        using namespace AnimeMMORPG::U06;
        for(const auto& E:TargetEffects)
        {
            if(E.Kind==EEffectKind::Slow&&E.Magnitude>0.&&E.DurationSeconds>0.)
                TargetCombat->Model->SlowAtBarrier(E.Magnitude,E.DurationSeconds);
            else if(E.Kind==EEffectKind::HardCC&&E.HardCC!=EHardCC::None&&E.DurationSeconds>0.)
            {
                if(TargetCombat->Model->HardAtBarrier(E.HardCC,E.DurationSeconds))
                    ApplyLifecycle(TargetCombat,C.TimestampSeconds,ECutoff::HardCC,false);
            }
            else if(E.Kind==EEffectKind::DoT&&E.Ticks>0&&E.Magnitude>0.)
                TargetCombat->Model->Effects().ApplyDoT(C.Id.Action.Source,C.SkillCode,E.SourceKey?E.SourceKey:C.SkillCode,E.Magnitude,EffectiveAttack,E.IntervalSeconds,E.Ticks,C.TimestampSeconds);
            else if(E.Kind==EEffectKind::StatMod&&E.DurationSeconds>0.)
                TargetCombat->Model->Effects().ApplyStatMod(C.Id.Action.Source,E.SourceKey?E.SourceKey:C.SkillCode,E.StatMod,E.Magnitude,E.DurationSeconds,C.TimestampSeconds);
            else if(E.Kind==EEffectKind::StateTag&&E.DurationSeconds>0.)
                TargetCombat->Model->Effects().GrantTag(E.Tag,E.DurationSeconds,C.TimestampSeconds);
        }
    }
    if(Defense!=EDefense::Parry && SourceCombat && SourceCombat->Model && SourceVital->IsAlive(C.Id.Action.Source))
    {
        using namespace AnimeMMORPG::U06;
        for(const auto& E:SelfEffects)
        {
            if(E.Kind==EEffectKind::Heal)SourceVital->ApplyHeal(FMath::RoundToInt(E.Magnitude),C.TimestampSeconds);
            else if(E.Kind==EEffectKind::Shield&&E.DurationSeconds>0.)SourceVital->AddSkillShield(E.SourceKey?E.SourceKey:C.SkillCode,FMath::RoundToInt(E.Magnitude),C.TimestampSeconds+E.DurationSeconds,C.TimestampSeconds);
            else if(E.Kind==EEffectKind::StatMod&&E.DurationSeconds>0.)SourceCombat->Model->Effects().ApplyStatMod(C.Id.Action.Source,E.SourceKey?E.SourceKey:C.SkillCode,E.StatMod,E.Magnitude,E.DurationSeconds,C.TimestampSeconds);
            else if(E.Kind==EEffectKind::StateTag&&E.DurationSeconds>0.)SourceCombat->Model->Effects().GrantTag(E.Tag,E.DurationSeconds,C.TimestampSeconds);
            else if(E.Kind==EEffectKind::AmmoAction)SourceCombat->Model->Ammo().Refill(FMath::RoundToInt(E.Magnitude),E.AmmoAction==EAmmoActionKind::RefillFull);
            else if(E.Kind==EEffectKind::EnergyRestore&&E.Magnitude>0.)SourceCombat->Model->RestoreEnergyAt(E.Magnitude,C.TimestampSeconds);
        }
    }
    if(const auto* Fixture=DefenseFixtureHits.Find(C.Id.Action))
        if(TargetCombat && TargetCombat->Model && !Result.bDied && Defense==EDefense::Hit)
        {
            if(Fixture->Slow>0)TargetCombat->Model->SlowAtBarrier(Fixture->Slow,Fixture->Duration);
            if(Fixture->Hard!=EHardCC::None && TargetCombat->Model->HardAtBarrier(Fixture->Hard,Fixture->Duration))
                ApplyLifecycle(TargetCombat,C.TimestampSeconds,ECutoff::HardCC,false);
        }
    for(TActorIterator<AU02NetworkState> It(GetWorld());It;++It)It->Confirm(DamageResults.Last());
    OnGeometryConfirmed.Broadcast(C);return true;
}
namespace
{
class FU03WorldCollector final : public AnimeMMORPG::U03::ITimelineResolver
{
public:
    TFunction<void(const AnimeMMORPG::U03::FActiveInterval&)> Emit;
    TFunction<void(const AnimeMMORPG::U03::FActionInstance&,bool)> Completed;
    void ObserveCompletion(const AnimeMMORPG::U03::FActionInstance& A,bool Natural) override {if(Completed)Completed(A,Natural);}
    TOptional<double> NextEvent(const AnimeMMORPG::U03::FTimelineModel&,double) override {return {};}
    void ResolveInterval(const AnimeMMORPG::U03::FActiveInterval& I) override {if(Emit)Emit(I);}
    void ResolveEvent(AnimeMMORPG::U03::FTimelineModel&,double) override {checkNoEntry();}
};
}
void UU02CollisionWorld::EmitInterval(UU02CombatComponent* C,const AnimeMMORPG::U03::FActiveInterval& I)
{
    FActiveSlice Slice;Slice.bEvaluate=true;Slice.BeginSeconds=I.Begin;Slice.EndSeconds=I.End;Slice.bEndExclusive=I.bEndExclusive;
    const double Span=CurrentTime-PreviousTime;
    Slice.BeginAlpha=Span>0?(I.Begin-PreviousTime)/Span:1;Slice.EndAlpha=Span>0?(I.End-PreviousTime)/Span:1;
    C->LastInterval=Slice;++C->IntervalCount;C->Publish(I.End);
    C->OnActiveInterval.Broadcast(I.Identity,Slice);
}
void UU02CollisionWorld::SpawnDueEntities(double At)
{
    using namespace AnimeMMORPG::U06;
    for(auto& Source:Sources)if(auto* C=Source.Component.Get())if(C->Model&&C->Model->Time()<=At)
    {
        const auto* A=C->Model->Current();if(!A)continue;
        if(!Ledger.IsAlive(A->Identity.Source))continue;
        const auto& S=A->GetSkillDefinition();
        for(const auto& W:S.Windows)
        {
            if(W.Delivery.Kind!=EDeliveryKind::Projectile&&W.Delivery.Kind!=EDeliveryKind::Trap&&W.Delivery.Kind!=EDeliveryKind::Zone)continue;
            const double SpawnAt=A->Start+W.ActiveStart;
            if(At<SpawnAt||SpawnAt>=A->Cutoff)continue;
            auto& SpawnedSet=SpawnedEntityWindows.FindOrAdd(A->Identity);
            if(SpawnedSet.Contains(W.HitIndex))continue;
            SpawnedSet.Add(W.HitIndex);
            auto* Pawn=CastChecked<AU01Character>(C->GetOwner());
            const FVector FootPos=Feet(Pawn);
            const FVector AimDir=FRotator(A->AimPitch,A->Yaw,0.).Vector().GetSafeNormal();
            if(W.Delivery.Kind==EDeliveryKind::Projectile)
            {
                FVector ProjDir=W.Delivery.bHorizontalProjectile?FRotator(0.,A->Yaw,0.).Vector().GetSafeNormal():AimDir;
                if(!W.Delivery.bHorizontalProjectile&&W.Delivery.GravityCmPerSec2>0.&&A->AimPitch>=-10.&&A->AimPitch<=15.)
                    ProjDir=FRotator(FMath::Clamp(A->AimPitch+6.,-60.,65.),A->Yaw,0.).Vector().GetSafeNormal();
                const FVector BaseOrigin=FootPos+FVector(0.,0.,W.Delivery.bHorizontalProjectile?90.:135.);
                FVector SpawnPos=BaseOrigin;
                const FVector MuzzleTest=BaseOrigin+ProjDir*35.;
                FCollisionQueryParams Params(SCENE_QUERY_STAT(U06Muzzle),false);
                for(const auto& Weak:IgnoredObstructionComponents)if(auto* Comp=Weak.Get())Params.AddIgnoredComponent(Comp);
                if(!GetWorld()->LineTraceTestByChannel(BaseOrigin,MuzzleTest,ECC_GameTraceChannel2,Params)&&EnvironmentLineClear(BaseOrigin,MuzzleTest))
                    SpawnPos=MuzzleTest;
                EntityWorld.SpawnProjectile(GetWorld(),Pawn,A->Identity,S.Id,S.Version,W.HitIndex,W.RawDamage,W.bBlockable,W.bParryable,W.bInterrupt,W.Delivery,W.OnHitTargetEffects,W.OnHitSelfEffects,SpawnPos,ProjDir,SpawnAt,A->bAimSteadyCaptured);
            }
            else
            {
                const FVector StartEye=FootPos+FVector(0.,0.,135.);
                const FVector FlatAim=FRotator(0.,A->Yaw,0.).Vector().GetSafeNormal2D();
                FVector TargetPt=FootPos+FlatAim*FMath::Min(W.Delivery.DeployMaxRangeCm,400.);
                if(A->AimPitch<-5.)
                {
                    const double Dist=FMath::Clamp(135./FMath::Sin(FMath::DegreesToRadians(-A->AimPitch)),50.,W.Delivery.DeployMaxRangeCm);
                    TargetPt=FootPos+FlatAim*Dist;
                }
                if(!W.Delivery.DeployLocalOffsetCm.IsNearlyZero())
                    TargetPt+=FRotator(0.,A->Yaw,0.).RotateVector(W.Delivery.DeployLocalOffsetCm);
                FHitResult Wall;FCollisionQueryParams Params(SCENE_QUERY_STAT(U06Deploy),false);
                for(const auto& Weak:IgnoredObstructionComponents)if(auto* Comp=Weak.Get())Params.AddIgnoredComponent(Comp);
                if(GetWorld()->LineTraceSingleByChannel(Wall,StartEye,TargetPt+FVector(0.,0.,40.),ECC_GameTraceChannel2,Params))
                    TargetPt=FVector(Wall.ImpactPoint.X,Wall.ImpactPoint.Y,FootPos.Z);
                const auto EKind=W.Delivery.Kind==EDeliveryKind::Trap?ECombatEntityKind::Trap:ECombatEntityKind::Zone;
                EntityWorld.SpawnTrapOrZone(GetWorld(),Pawn,EKind,A->Identity,S.Id,S.Version,W.HitIndex,W.RawDamage,W.bBlockable,W.bParryable,W.bInterrupt,W.Delivery,W.OnHitTargetEffects,W.OnHitSelfEffects,TargetPt,SpawnAt);
            }
        }
    }
}
void UU02CollisionWorld::CollectCurrent(double Through,TArray<FHitCandidate>& Out)
{
    using namespace AnimeMMORPG::U06;
    for(auto& Source:Sources)if(auto* C=Source.Component.Get())if(C->Model&&C->Model->Time()<=SimulationTime)
    {
        C->RememberCurrent(SimulationTime);ObserveCombat(C);
        const auto* A=C->Model->Current();if(!A)continue;
        const auto& D=A->GetDefinition();const auto& S=A->GetSkillDefinition();
        for(const auto& W:S.Windows)
        {
            if(W.Delivery.Kind==EDeliveryKind::SelfUtility||W.Delivery.Kind==EDeliveryKind::Projectile||W.Delivery.Kind==EDeliveryKind::Trap||W.Delivery.Kind==EDeliveryKind::Zone)continue;
            const double Begin=FMath::Max(SimulationTime,A->Start+W.ActiveStart);
            const double End=FMath::Min(Through,FMath::Min(A->Start+W.ActiveEnd,A->Cutoff));
            if(Begin>End||Begin>=A->Start+W.ActiveEnd||Begin>=A->Cutoff)continue;
            FPending P;P.Component=C;P.Action=A->Identity;P.Yaw=A->Yaw;
            P.DefinitionId=uint8(D.Id);P.DefinitionVersion=S.Version;P.RawDamage=W.RawDamage;
            P.bBlockable=W.bBlockable;P.bParryable=W.bParryable;P.bInterrupt=W.bInterrupt;
            P.HitIndex=W.HitIndex;P.SkillCode=S.Id.Code;P.Delivery=W.Delivery;
            P.Slice.bEvaluate=true;P.Slice.BeginSeconds=Begin;P.Slice.EndSeconds=End;
            P.Slice.bEndExclusive=End==A->Start+W.ActiveEnd||End==A->Cutoff;
            const double Span=CurrentTime-PreviousTime;
            P.Slice.BeginAlpha=Span>0?(Begin-PreviousTime)/Span:1;P.Slice.EndAlpha=Span>0?(End-PreviousTime)/Span:1;
            CollectHitCandidates(P,Out);
        }
    }
    if(!EntityWorld.GetEntities().IsEmpty())
    {
        TArray<FHurtboxSample> Samples;
        Samples.Reserve(Hurts.Num());
        auto SamplePos=[&](FVector Prev,FVector Curr,double At)
        {return FMath::Lerp(Prev,Curr,CurrentTime>PreviousTime?FMath::Clamp((At-PreviousTime)/(CurrentTime-PreviousTime),0.,1.):1.);};
        for(const auto& H:Hurts)
        {
            auto* Shape=H.Component.Get();
            if(!Shape||!Shape->IsQueryCollisionEnabled()||Shape->GetOwner()->IsActorBeingDestroyed()||H.AvailableFrom>Through)continue;
            FHurtboxSample HS;
            HS.Life=H.Current.Life;HS.HurtboxId=Shape->StableHurtboxId;HS.Radius=H.Current.Radius;HS.Owner=Shape->GetOwner();
            const bool Continuous=H.Previous.Life==H.Current.Life&&H.Previous.Epoch==H.Current.Epoch;
            HS.Center0=Continuous?SamplePos(H.Previous.Position,H.Current.Position,SimulationTime):H.Current.Position;
            HS.Center1=Continuous?SamplePos(H.Previous.Position,H.Current.Position,Through):H.Current.Position;
            if(auto* TargetPawn=Cast<AU01Character>(Shape->GetOwner()))
            {
                if(auto* M=TargetPawn->GetU01Movement();M->HasDodgePlan())
                {
                    const FVector Rel=Shape->GetComponentLocation()-TargetPawn->GetActorLocation();
                    HS.Center0=M->DodgePositionAt(SimulationTime)+Rel;
                    HS.Center1=M->DodgePositionAt(Through)+Rel;
                }
            }
            Samples.Add(HS);
        }
        auto CanDmg=[this](const AActor* Src,const AActor* Tgt)
        {
            const bool EncPair=AU03Encounter::ForSubject(Src)||AU03Encounter::ForSubject(Tgt);
            if(EncPair)return AU03Encounter::CanDamage(Src,Tgt);
            const bool SparPair=AU06SparringArena::ForSubject(Src)||AU06SparringArena::ForSubject(Tgt);
            if(SparPair)return AU06SparringArena::CanDamage(Src,Tgt);
            const bool PvPPair=UU09PvPMatchSubsystem::ForSubject(Src)||UU09PvPMatchSubsystem::ForSubject(Tgt);
            if(PvPPair)return UU09PvPMatchSubsystem::CanDamage(Src,Tgt);
            const bool DungeonPair=UU09DungeonWorldSubsystem::ForSubject(Src)||UU09DungeonWorldSubsystem::ForSubject(Tgt);
            if(DungeonPair)return UU09DungeonWorldSubsystem::CanDamage(Src,Tgt);
            const bool PvEPair=UU08PvEWorldSubsystem::ForSubject(Src)||UU08PvEWorldSubsystem::ForSubject(Tgt);
            if(PvEPair)return UU08PvEWorldSubsystem::CanDamage(Src,Tgt);
            if(Cast<AU01Character>(Tgt)&&!bCharacterFixtureTargets&&!DefenseEnemies.ContainsByPredicate([&](const FDefenseEnemy& E){return (E.Actor.Get()==Src&&E.Target.Get()==Tgt)||(E.Actor.Get()==Tgt&&E.Target.Get()==Src);}))return false;
            return true;
        };
        auto SrcAlive=[this](FLifeId Life){return Ledger.IsAlive(Life);};
        auto ClearCheck=[this](FVector O,FVector C,double R){return Unobstructed(O,C,R);};
        EntityWorld.CollectContacts(SimulationTime,Through,Samples,CanDmg,SrcAlive,ClearCheck,Out);
    }
    Out.RemoveAll([&](const FHitCandidate& Hit)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE_CONDITIONAL(U04C1_DedupFilter,C1Profile.Enabled);
        if(!Ledger.CanResolveHit(Hit)){if(C1Profile.Active&&Ledger.HasResolvedHit(Hit.Id))++C1Profile.Suppressed;return true;}
        bool SourceAlive=false,TargetAlive=false;
        for(const auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model&&C->Model->GetLife()==Hit.Id.Action.Source)
            if(auto* V=C->GetOwner()->FindComponentByClass<UU02VitalComponent>())SourceAlive=V->IsAlive(Hit.Id.Action.Source)&&FMath::IsFinite(V->GetAttackFactor())&&V->GetAttackFactor()>=0;
        for(const auto& H:Hurts)if(auto* Shape=H.Component.Get())if(Shape->GetSubject()==Hit.Id.Target)
            if(auto* V=Shape->GetOwner()->FindComponentByClass<UU02VitalComponent>())TargetAlive=V->IsAlive(Hit.Id.Target);
        return !SourceAlive||!TargetAlive;
    });
    Out.Sort(CandidateLess);
}
bool UU02CollisionWorld::ApplyLifecycle(UU02CombatComponent* C,double At,AnimeMMORPG::U03::ECutoff Reason,bool Landing)
{
    if(!C||!C->Model||!FMath::IsFinite(At)||At<C->Model->Time())return false;
    if(bDraining)
    {
        if(C->Model->Time()!=At)return false;
        const auto* A=C->Model->Current();const FActionId Id=A?A->Identity:FActionId{};
        const bool Accepted=Landing?C->Model->GroundedAtBarrier(true):C->Model->CancelAtBarrier(Reason);
        LifecycleAudit.Add({C->Model->GetLife(),Reason,At,Accepted});if(LifecycleAudit.Num()>512)LifecycleAudit.RemoveAt(0,LifecycleAudit.Num()-512);
        if(Accepted&&!Landing)
        {
            if(Id.Sequence)Ledger.InvalidateAction(Id,At);
            C->Snapshot.Phase=uint8(EPhase::Cancelled);
            if(Reason==AnimeMMORPG::U03::ECutoff::Death)Ledger.MarkDead(C->Model->GetLife());
        }
        return Accepted;
    }
    const uint64 Serial=++NextLifecycle;LifecycleEvents.Add({C,At,Reason,Landing,Serial});
    DrainAt(At);const bool Accepted=LifecycleResults.FindRef(Serial);LifecycleResults.Remove(Serial);return Accepted;
}
void UU02CollisionWorld::DrainAt(double Now)
{
    TRACE_CPUPROFILER_EVENT_SCOPE_CONDITIONAL(U04C1_WorldUpdate,C1Profile.Enabled);
    if(bDraining||GetWorld()->GetNetMode()==NM_Client||!FMath::IsFinite(Now)||Now<CurrentTime||GetWorld()->bIsTearingDown)return;
    TGuardValue<bool> Draining(bDraining,true);
    Sources.Sort([](const auto& A,const auto& B){const auto* CA=A.Component.Get();const auto* CB=B.Component.Get();return CA&&CB?CA->GetCombatSnapshot().PawnId.ToString()<CB->GetCombatSnapshot().PawnId.ToString():CA!=nullptr;});
    if(Now>CurrentTime)Capture(Now);
    if(SimulationTime<0)
    {SimulationTime=Now;for(const auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model)SimulationTime=FMath::Min(SimulationTime,C->Model->Time());}
    bool First=true;
    TFunction<FVector(AActor*,double)> EncounterFeet=[&](AActor* A,double At)
    {
        for(const auto& S:Sources)if(auto* C=S.Component.Get())if(C->GetOwner()==A)
        {
            auto* Motor=C->Character()->GetU01Movement();
            if(Motor->HasDodgePlan())return Motor->DodgePositionAt(At)-FVector(0,0,C->Character()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
            const double Alpha=CurrentTime>PreviousTime?FMath::Clamp((At-PreviousTime)/(CurrentTime-PreviousTime),0.,1.):1.;
            return S.Previous.Life==S.Current.Life&&S.Previous.Epoch==S.Current.Epoch?FMath::Lerp(S.Previous.Position,S.Current.Position,Alpha):S.Current.Position;
        }
        return A->GetActorLocation();
    };
    while(First||SimulationTime<Now)
    {
        First=false;SpawnDueEntities(SimulationTime);double Boundary=Now;
        for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model)
        {if(C->Model->Time()>SimulationTime)Boundary=FMath::Min(Boundary,C->Model->Time());else Boundary=FMath::Min(Boundary,C->Model->NextBoundaryThrough(Now));}
        for(const auto& E:LifecycleEvents)if(E.At>=SimulationTime)Boundary=FMath::Min(Boundary,E.At);
        TArray<AActor*> BatchPawns;
        for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model&&(C->Model->Dodge().Moving(SimulationTime)||C->Model->SkillMotion().Moving(SimulationTime)))BatchPawns.Add(C->GetOwner());
        for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model)
        {
            const auto& D=C->Model->Dodge();
            const auto& SM=C->Model->SkillMotion();
            auto* Motor=C->Character()->GetU01Movement();
            const bool bAnyMotion=D.Moving(SimulationTime)||SM.Moving(SimulationTime);
            if(Motor->HasDodgePlan()&&!bAnyMotion)
            {
                S.Previous.Position=S.Current.Position=Feet(C->Character());
                for(auto& H:Hurts)if(auto* Shape=H.Component.Get())if(Shape->GetOwner()==C->GetOwner())H.Previous.Position=H.Current.Position=Shape->GetComponentLocation();
            }
            if(D.Moving(SimulationTime))
                Motor->PlanDodge(SimulationTime,FMath::Min(D.MotionEnd,SimulationTime+1./240.),D.Direction,C->Model->GetLife().Generation,D.Sequence,BatchPawns);
            else if(SM.Moving(SimulationTime))
                Motor->PlanAuthorityMotion(SimulationTime,FMath::Min(SM.End,SimulationTime+1./240.),SM.Direction,SM.SpeedCmPerSec,C->Model->GetLife().Generation,SM.Sequence+1000000ull,BatchPawns);
            else
                Motor->PlanDodge(SimulationTime,SimulationTime,D.Direction,C->Model->GetLife().Generation,D.Sequence,BatchPawns);
            Boundary=Motor->NextDodgePathBoundary(SimulationTime,Boundary);
        }
        // Solve moving capsules simultaneously. Previews ignore the other active
        // dodgers' stale transforms; relative CCD constrains both retained paths.
        for(;;)
        {
            TOptional<double> Earliest;UU01CharacterMovement* FirstMotor=nullptr;UU01CharacterMovement* SecondMotor=nullptr;
            for(int32 I=0;I<Sources.Num();++I)for(int32 J=I+1;J<Sources.Num();++J)
            {
                auto* CA=Sources[I].Component.Get();auto* CB=Sources[J].Component.Get();if(!CA||!CB)continue;
                auto* PA=CA->Character();auto* PB=CB->Character();auto* MA=PA->GetU01Movement();auto* MB=PB->GetU01Movement();
                if(!MA->HasDodgePlan()&&!MB->HasDodgePlan())continue;
                const auto* ShapeA=PA->GetCapsuleComponent();const auto* ShapeB=PB->GetCapsuleComponent();
                if(ShapeA->GetCollisionResponseToChannel(ShapeB->GetCollisionObjectType())!=ECR_Block||ShapeB->GetCollisionResponseToChannel(ShapeA->GetCollisionObjectType())!=ECR_Block)continue;
                auto Position=[&](AU01Character* P,UU01CharacterMovement* M,double T){return M->HasDodgePlan()?M->DodgePositionAt(T):P->GetActorLocation();};
                const double Radius=ShapeA->GetScaledCapsuleRadius()+ShapeB->GetScaledCapsuleRadius()+.01;
                const double Half=ShapeA->GetScaledCapsuleHalfHeight()+ShapeB->GetScaledCapsuleHalfHeight()-Radius+.01;
                auto Contact=AnimeMMORPG::U03::CapsuleContact(Position(PA,MA,SimulationTime),Position(PA,MA,Boundary),Position(PB,MB,SimulationTime),Position(PB,MB,Boundary),Radius,Half);
                if(Contact.IsSet())
                {
                    const double At=FMath::Lerp(SimulationTime,Boundary,Contact.GetValue());
                    if((MA->CanClipDodgePath(At)||MB->CanClipDodgePath(At))&&(!Earliest.IsSet()||At<Earliest.GetValue()))
                    {Earliest=At;FirstMotor=MA;SecondMotor=MB;}
                }
            }
            if(!Earliest.IsSet())break;
            FirstMotor->ClipDodgePath(Earliest.GetValue());SecondMotor->ClipDodgePath(Earliest.GetValue());
            if(Earliest.GetValue()>SimulationTime)Boundary=FMath::Min(Boundary,Earliest.GetValue());
        }
        for(TActorIterator<AU03Encounter> E(GetWorld());E;++E)Boundary=FMath::Min(Boundary,E->NextBoundary(SimulationTime,Boundary,EncounterFeet,Triangles));
        if(!EntityWorld.GetEntities().IsEmpty())
        {
            auto FirstWall=[this](FVector A,FVector B)->TOptional<double>
            {
                FCollisionQueryParams Params(SCENE_QUERY_STAT(U06EntityWall),false);
                for(const auto& Weak:IgnoredObstructionComponents)if(auto* Comp=Weak.Get())Params.AddIgnoredComponent(Comp);
                FHitResult Hit;
                if(GetWorld()->LineTraceSingleByChannel(Hit,A,B,ECC_GameTraceChannel2,Params))
                    return double(Hit.Time);
                return {};
            };
            Boundary=EntityWorld.NextBoundary(SimulationTime,Boundary,FirstWall);
        }
        TArray<FHitCandidate> Candidates;CollectCurrent(Boundary,Candidates);
        const double Stop=Candidates.IsEmpty()?Boundary:FMath::Min(Boundary,Candidates[0].TimestampSeconds);
        for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model&&C->Model->Time()<=Stop)
        {
            FU03WorldCollector Collector;Collector.Emit=[this,C](const auto& I){EmitInterval(C,I);};
            check(C->Model->ArriveAtBarrier(Stop,Collector));C->Publish(Stop);
        }
        SimulationTime=Stop;
        for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model)
        {
            auto* M=C->Character()->GetU01Movement();
            if(C->Model->Dodge().Moving(Stop)||Stop==C->Model->Dodge().MotionEnd)M->CommitDodge(Stop);
            else if(C->Model->SkillMotion().Sequence&&(C->Model->SkillMotion().Moving(Stop)||Stop==C->Model->SkillMotion().End))M->CommitAuthorityMotion(Stop,C->Model->GetLife().Generation,C->Model->SkillMotion().Sequence+1000000ull,Stop==C->Model->SkillMotion().End);
            if(M->HasDodgePlan()&&M->DodgeLostGround())ApplyLifecycle(C,Stop,AnimeMMORPG::U03::ECutoff::LostGround,false);
        }
        // Lifecycle mutation has an explicit authority timestamp and precedes new endpoint contact.
        auto ApplyLifecycleGroup=[&]()
        {
            LifecycleEvents.Sort([](const auto& A,const auto& B){return A.At!=B.At?A.At<B.At:A.Serial<B.Serial;});
            for(int32 I=0;I<LifecycleEvents.Num();)
            {
                if(LifecycleEvents[I].At!=Stop){++I;continue;}
                const auto E=LifecycleEvents[I];LifecycleEvents.RemoveAt(I);
                LifecycleResults.Add(E.Serial,ApplyLifecycle(E.Combat.Get(),Stop,E.Reason,E.Landing));
            }
        };
        ApplyLifecycleGroup();
        TMap<FActionId,double> EndpointYaws;
        for(const auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model)if(const auto* A=C->Model->Current())EndpointYaws.Add(A->Identity,A->Yaw);
        for(TActorIterator<AU03Encounter> E(GetWorld());E;++E)E->BeforeContacts(Stop,EncounterFeet);
        if(auto* PvP=GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())PvP->BeforeContacts(Stop);
        if(auto* Dungeon=GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())Dungeon->BeforeContacts(Stop,EncounterFeet);
        if(auto* PvE=GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())PvE->BeforeContacts(Stop,EncounterFeet);
        // AI's final startup sample can change the newly active sword yaw. Re-collect
        // this unconfirmed endpoint after that barrier event, never keep old-yaw candidates.
        TSet<FActionId> ChangedYaw;
        for(const auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model)if(const auto* A=C->Model->Current())if(const auto* Old=EndpointYaws.Find(A->Identity))if(*Old!=A->Yaw)ChangedYaw.Add(A->Identity);
        if(!ChangedYaw.IsEmpty())
        {
            Candidates.RemoveAll([&](const auto& H){return ChangedYaw.Contains(H.Id.Action);});
            TArray<FHitCandidate> Fresh;CollectCurrent(Stop,Fresh);for(const auto& H:Fresh)if(ChangedYaw.Contains(H.Id.Action))Candidates.Add(H);
            Candidates.Sort(CandidateLess);
        }
        // ALL models are at Stop and unfinalized. Each death/cutoff applies before the next
        // timestamp/source/event/hurtbox candidate. Callback-created endpoint events are re-collected.
        UU09PvPMatchSubsystem* PvPAtStop=GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>();
        TArray<FHitCandidate> PvPPreStopCands;
        AU01Character* PvPFighterA=nullptr;
        AU01Character* PvPFighterB=nullptr;
        bool bPvPBothAliveAtStop=false;
        if(PvPAtStop&&PvPAtStop->IsMatchActiveNow())
        {
            PvPFighterA=PvPAtStop->GetFighterPawn(0);
            PvPFighterB=PvPAtStop->GetFighterPawn(1);
            bPvPBothAliveAtStop=PvPFighterA&&PvPFighterB&&PvPFighterA->Vital&&PvPFighterB->Vital
                &&!PvPFighterA->Vital->GetSnapshot().bDead&&!PvPFighterB->Vital->GetSnapshot().bDead;
            if(bPvPBothAliveAtStop)
            {
                for(const auto& Hit:Candidates)
                {
                    if(Hit.TimestampSeconds==Stop)
                    {
                        const bool bAtoB=(Hit.Id.Action.Source.Pawn==PvPFighterA->NetworkPawnId&&Hit.Id.Target.Pawn==PvPFighterB->NetworkPawnId);
                        const bool bBtoA=(Hit.Id.Action.Source.Pawn==PvPFighterB->NetworkPawnId&&Hit.Id.Target.Pawn==PvPFighterA->NetworkPawnId);
                        if(bAtoB||bBtoA)PvPPreStopCands.Add(Hit);
                    }
                }
            }
        }
        for(;;)
        {
            bool Resolved=false;
            for(const auto& Hit:Candidates)if(Hit.TimestampSeconds==Stop&&ResolveHit(Hit))Resolved=true;
            ApplyLifecycleGroup();
            Candidates.Empty();CollectCurrent(Stop,Candidates);
            if(Candidates.IsEmpty())break;
            if(!Resolved){for(const auto& Hit:Candidates)if(ResolveHit(Hit))Resolved=true;if(!Resolved)break;Candidates.Empty();CollectCurrent(Stop,Candidates);if(Candidates.IsEmpty())break;}
        }
        // U09-Q3: Equal-timestamp Simultaneous KO evaluation in L_U09_PvPArena (never affects non-PvP worlds or staggered timestamps).
        if(bPvPBothAliveAtStop&&PvPAtStop&&PvPAtStop->IsMatchActiveNow())
        {
            const bool bDeadA=PvPFighterA->Vital->GetSnapshot().bDead;
            const bool bDeadB=PvPFighterB->Vital->GetSnapshot().bDead;
            if(bDeadA&&bDeadB)
            {
                PvPAtStop->MarkSimultaneousKOAuthority(Stop);
            }
            else if(bDeadA!=bDeadB)
            {
                AU01Character* DeadF=bDeadA?PvPFighterA:PvPFighterB;
                AU01Character* LiveF=bDeadA?PvPFighterB:PvPFighterA;
                for(const auto& Cand:PvPPreStopCands)
                {
                    if(Cand.Id.Action.Source.Pawn!=DeadF->NetworkPawnId||Cand.Id.Target.Pawn!=LiveF->NetworkPawnId)
                        continue;
                    if(Ledger.HasResolvedHit(Cand.Id))
                        continue;
                    double EffAtk=DeadF->Vital->GetAttackFactor();
                    double Crit=DeadF->Vital->GetBaseCritChance();
                    if(DeadF->Combat&&DeadF->Combat->Model)
                    {
                        EffAtk*=DeadF->Combat->Model->Effects().GetAttackMultiplier(Stop);
                        Crit+=DeadF->Combat->Model->Effects().GetCritBonus(Stop);
                    }
                    AnimeMMORPG::U03::EDefense Def=AnimeMMORPG::U03::EDefense::Hit;
                    double DefBonus=0.;
                    if(LiveF->Combat&&LiveF->Combat->Model&&LiveF->Combat->Model->Time()==Stop)
                    {
                        Def=LiveF->Combat->Model->DefendAtBarrier(Cand.ToSource,Cand.AttackDirection,Cand.bBlockable,Cand.bParryable);
                        DefBonus=LiveF->Combat->Model->Effects().GetDefenseBonus(Stop);
                    }
                    if(Def!=AnimeMMORPG::U03::EDefense::Parry)
                    {
                        const double Roll=FixtureCritRoll>=0?FixtureCritRoll:FMath::Min(double(FMath::FRand()),1.-DBL_EPSILON);
                        const double BlockMul=(Def==AnimeMMORPG::U03::EDefense::Block)?0.30:1.0;
                        const FDamageResult SimRes=LiveF->Vital->ApplyResolvedModified(Cand,EffAtk,Roll,BlockMul,Crit,DefBonus,DeadF);
                        if(SimRes.bApplied)
                        {
                            DamageResults.Add({Cand,SimRes,Roll});
                            PvPAtStop->RecordConfirmedHitAuthority(DeadF,LiveF,SimRes,false);
                            if(SimRes.bDied)
                            {
                                PvPAtStop->MarkSimultaneousKOAuthority(Stop);
                                break;
                            }
                        }
                    }
                }
            }
        }
        // Advance U06 DoTs/effects at committed barrier Stop before entity advance & completion.
        {
            auto IsAlivePred=[this](FLifeId Life){return Ledger.IsAlive(Life);};
            for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model)
            {
                TArray<AnimeMMORPG::U06::FDueDoTTick> DueTicks;
                C->Model->Effects().Advance(Stop,DueTicks,IsAlivePred);
                if(!DueTicks.IsEmpty())
                {
                    if(auto* TV=C->GetOwner()->FindComponentByClass<UU02VitalComponent>())
                    {
                        const double DefBonus=C->Model->Effects().GetDefenseBonus(Stop);
                        for(const auto& Tick:DueTicks)
                        {
                            if(!Ledger.IsAlive(Tick.SourceLife)||!TV->IsAlive(C->Model->GetLife()))continue;
                            AActor* DotSourceActor=nullptr;
                            for(const auto& Src:Sources)if(auto* SC=Src.Component.Get())if(SC->Model&&SC->Model->GetLife()==Tick.SourceLife){DotSourceActor=SC->GetOwner();break;}
                            TV->ApplyResolvedDoT(Tick.RawDamage,Tick.AttackFactor,Tick.Timestamp,DefBonus,DotSourceActor);
                        }
                    }
                }
            }
            EntityWorld.Advance(Stop,IsAlivePred);
        }
        for(auto& S:Sources)if(auto* C=S.Component.Get())if(C->Model&&C->Model->Time()==Stop)
        {
            FU03WorldCollector Collector;Collector.Emit=[this,C](const auto& I){EmitInterval(C,I);};
            Collector.Completed=[this,C](const auto& A,bool Natural)
            {
                // Output only, after final authority completion/cancellation.
                if(U04B::Enabled(GetWorld()))
                {auto J=C->GetDiagnostics();J->SetNumberField(TEXT("action"),double(A.Identity.Sequence));J->SetNumberField(TEXT("start"),A.Start);J->SetNumberField(TEXT("end"),A.End());J->SetNumberField(TEXT("at"),Natural?A.End():A.Cutoff);J->SetBoolField(TEXT("natural"),Natural);U04B::Event(GetWorld(),TEXT("ActionCompleted"),J);}
                if(!Natural||DamageResults.ContainsByPredicate([&](const FConfirmedDamage& R){return R.Hit.Id.Action==A.Identity;}))return;
                for(TActorIterator<AU02NetworkState> N(GetWorld());N;++N)N->PresentAuthority(C,A.Identity.Sequence,A.End(),1);
            };
            check(C->Model->FinishBarrier(Collector));
            if(auto* Pawn=C->Character();Pawn&&Pawn->Vital)
            {
                for(const auto& E:C->Model->ConsumePendingCastSelfEffects())
                {
                    if(E.Kind==AnimeMMORPG::U06::EEffectKind::Heal)Pawn->Vital->ApplyHeal(FMath::RoundToInt(E.Magnitude),Stop);
                    else if(E.Kind==AnimeMMORPG::U06::EEffectKind::Shield&&E.DurationSeconds>0.)
                        Pawn->Vital->AddSkillShield(E.SourceKey?E.SourceKey:1001ull,FMath::RoundToInt(E.Magnitude),Stop+E.DurationSeconds,Stop);
                }
            }
            C->Publish(Stop);ObserveCombat(C);
        }
        for(TActorIterator<AU03Encounter> E(GetWorld());E;++E)E->AfterBarrier(Stop);
        if(auto* PvP=GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())PvP->AfterBarrier(Stop);
        if(auto* Dungeon=GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())Dungeon->AfterBarrier(Stop);
        if(auto* PvE=GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())PvE->AfterBarrier(Stop);
    }
    // New input is admitted only AFTER the complete old world barrier at Now.
    for(auto& S:Sources)if(auto* C=S.Component.Get())C->ProcessQueuedIntents(Now);
    SpawnDueEntities(Now);
    for(const auto& R:Hurts)if(auto* H=R.Component.Get())if(auto* V=H->GetOwner()->FindComponentByClass<UU02VitalComponent>())V->Refresh(Now);
    DrawVitalHUD();
}
bool UU02CollisionWorld::FixtureSpend(UU02CombatComponent* C,AnimeMMORPG::U03::EAction Skill)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    if(!C||!C->Model||GetWorld()->GetNetMode()==NM_Client)return false;
    DrainAt(GetWorld()->GetTimeSeconds());
    // This fixture tests resource/snapshot integration; it never starts Q/E gameplay.
    const bool Accepted=C->Model->SpendResourceFixture(Skill);
    C->Publish(C->Model->Time(),true);return Accepted;
#endif
}

bool UU02CollisionWorld::SelectDebugAction(uint64 Sequence)
{
#if !UE_BUILD_SHIPPING
    if(!GetWorld()->GetMapName().EndsWith(TEXT("L_CharacterCombatLab"))&&!GetWorld()->GetMapName().EndsWith(TEXT("L_NetworkLab")))return false;
    auto* PC=GetWorld()->GetFirstPlayerController();auto* C=PC?Cast<AU01Character>(PC->GetPawn()):nullptr;if(!C||!C->HasAuthority())return false;
    auto S=C->Combat->GetCombatSnapshot();DebugAction={{S.PawnId,S.LifeGeneration},Sequence?Sequence:S.ActionSequence+1};
    DebugHurts.Empty();bSelectedDebug=true;FlushPersistentDebugLines(GetWorld());
    return true;
#else
    return false;
#endif
}
void UU02CollisionWorld::RecordSelected(const FPending& P,FLifeId Target,uint32 Hurtbox,FVector Feet,FVector Center,double Radius,double Time,const FString& Result)
{
    if(!bSelectedDebug||!(P.Action==DebugAction)||(Center-Feet).Size()>400)return;
    FHitId Id{P.Action,Target};
    auto* Existing=DebugHurts.FindByPredicate([&](const FDebugHurt& D){return D.Hit==Id&&D.Hurtbox==Hurtbox;});
    if(Existing&&(Existing->Result==TEXT("CONFIRMED")||Existing->Result==TEXT("VALID")||Result!=TEXT("VALID")))return;
    FDebugHurt D;D.Hit=Id;D.Hurtbox=Hurtbox;D.Feet=Feet;D.Center=Center;D.Yaw=P.Yaw;D.Radius=Radius;D.Time=Time;D.Origin=Feet+FVector(0,0,90);D.Nearest=SphereNearest(D.Origin,Center,Radius);D.Result=Result;
    if(Result==TEXT("BLOCKED"))
    {
        FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(U02SelectedWall),false);
        for(auto Weak:IgnoredObstructionComponents)if(auto* Comp=Weak.Get())Params.AddIgnoredComponent(Comp);
        if(GetWorld()->LineTraceSingleByChannel(Hit,D.Origin,D.Nearest,ECC_GameTraceChannel2,Params))
        {D.bHasBlock=true;D.BlockPoint=Hit.ImpactPoint;D.Wall=GetPathNameSafe(Hit.GetComponent());}
        else for(const auto& E:Environment)if(E.bSupported)
        {
            for(int I=E.FirstTriangle;I<E.FirstTriangle+E.TriangleCount;++I)if(SegmentTriangleClosed(D.Origin,D.Nearest,Triangles[I]))
            {
                const auto& T=Triangles[I];FVector N=FVector::CrossProduct(T.B-T.A,T.C-T.A);double Den=FVector::DotProduct(N,D.Nearest-D.Origin);
                D.bHasBlock=true;D.BlockPoint=Den!=0?D.Origin+(D.Nearest-D.Origin)*(FVector::DotProduct(N,T.A-D.Origin)/Den):D.Origin;D.Wall=GetPathNameSafe(E.Component.Get());break;
            }
            if(D.bHasBlock)break;
        }
    }
    if(Existing)*Existing=D;else DebugHurts.Add(D);
    UE_LOG(LogU02Collision,Display,TEXT("U02D_SELECTED action=%s:%llu:%llu target=%s:%llu hurtbox=%u time=%.17g result=%s origin=(%s) center=(%s) nearest=(%s) radius=%.17g block=(%s) wall=%s"),
        *P.Action.Source.Pawn.ToString(),P.Action.Source.Generation,P.Action.Sequence,*Target.Pawn.ToString(),Target.Generation,Hurtbox,Time,*D.Result,*D.Origin.ToString(),*D.Center.ToString(),*D.Nearest.ToString(),Radius,*D.BlockPoint.ToString(),*D.Wall);
}
void UU02CollisionWorld::DrawSelectedAction()
{
    if(!bSelectedDebug)return;
    int Count=0;for(const auto& C:Confirmed)if(C.Id.Action==DebugAction)++Count;
    if(GEngine)GEngine->AddOnScreenDebugMessage(290002,.1f,FColor::White,FString::Printf(TEXT("SELECTED %s:%llu:%llu | action hits %d | frozen query only"),*DebugAction.Source.Pawn.ToString(),DebugAction.Source.Generation,DebugAction.Sequence,Count));
    for(const auto& D:DebugHurts)
    {
        FColor Color=D.Result==TEXT("CONFIRMED")?FColor::Green:D.Result==TEXT("BLOCKED")?FColor::Red:D.Result==TEXT("OUTSIDE")?FColor::Silver:FColor::Yellow;
        DrawDebugBox(GetWorld(),AttackCenter(D.Feet,D.Yaw),FVector(100,60,90),FRotator(0,D.Yaw,0).Quaternion(),FColor::Cyan,false,0,1,1);
        DrawDebugSphere(GetWorld(),D.Center,D.Radius,24,Color,false,0,1,1.5f);
        DrawDebugSphere(GetWorld(),D.Origin,3,8,FColor::Magenta,false,0,1);DrawDebugSphere(GetWorld(),D.Nearest,3,8,FColor::Yellow,false,0,1);
        DrawDebugLine(GetWorld(),D.Origin,D.Nearest,Color,false,0,1,3);
        DrawDebugString(GetWorld(),D.Center+FVector(0,0,D.Radius+10),FString::Printf(TEXT("%s:%llu HB%u %s"),*D.Hit.Target.Pawn.ToString().Left(8),D.Hit.Target.Generation,D.Hurtbox,*D.Result),nullptr,Color,0,true);
        if(D.bHasBlock){DrawDebugPoint(GetWorld(),D.BlockPoint,15,FColor::Red,false,0,1);DrawDebugString(GetWorld(),D.BlockPoint+FVector(0,0,10),FString::Printf(TEXT("WALL BLOCK %s"),*FPaths::GetCleanFilename(D.Wall)),nullptr,FColor::Red,0);}
    }
}
namespace
{
FAutoConsoleCommandWithWorldAndArgs SelectU02Action(TEXT("U02DebugAction"),TEXT("Lab only: 0 freezes next local action; explicit sequence selects that action going forward"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* W){if(W)if(auto* S=W->GetSubsystem<UU02CollisionWorld>())S->SelectDebugAction(Args.Num()?FCString::Strtoui64(*Args[0],nullptr,10):0);}));
FAutoConsoleCommandWithWorldAndArgs CornerU02Fixture(TEXT("U02CornerCase"),TEXT("Lab-only action66 reconstruction: open or blocked"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* W)
    {
#if !UE_BUILD_SHIPPING
        if(!W||!W->GetMapName().EndsWith(TEXT("L_CharacterCombatLab")))return;
        auto* PC=W->GetFirstPlayerController();auto* C=PC?Cast<AU01Character>(PC->GetPawn()):nullptr;if(!C||!C->HasAuthority()||C->Combat->GetCombatSnapshot().bLocked)return;
        C->GetU01Movement()->ResetFixtureState();
        FVector Feet(162.889,-9181.335,2.15);double Yaw=90.720003351569176;
        if(Args.Num()&&Args[0].Equals(TEXT("blocked"),ESearchCase::IgnoreCase)){Feet.X=120;Yaw=80.6;}
        if(Args.Num()&&Args[0].Equals(TEXT("outside"),ESearchCase::IgnoreCase)){Feet.X=400;Yaw=90;}
        C->SetActorLocation(Feet+FVector(0,0,C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),false,nullptr,ETeleportType::TeleportPhysics);
        C->SetActorRotation(FRotator(0,Yaw,0));PC->SetControlRotation(FRotator(0,Yaw,0));C->GetU01Movement()->SetMovementMode(MOVE_Walking);
        W->GetSubsystem<UU02CollisionWorld>()->SelectDebugAction(0);
#endif
    }));
}

bool UU02CollisionWorld::SetLabCritRoll(double Roll)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    const bool Lab=GetWorld()->GetMapName().EndsWith(TEXT("L_CharacterCombatLab"))||GetWorld()->GetMapName().EndsWith(TEXT("L_NetworkLab"));
    if(!Lab||GetWorld()->GetNetMode()==NM_Client||!FMath::IsFinite(Roll)||(Roll!=-1&&(Roll<0||Roll>=1)))return false;
    FixtureCritRoll=Roll;UE_LOG(LogU02Collision,Display,TEXT("U02E_FIXTURE critRoll=%.17g mode=%s productionCrit=5%%"),Roll,Roll>=.05?TEXT("CRIT_OFF"):Roll>=0?TEXT("CRIT_FORCED"):TEXT("NORMAL"));return true;
#endif
}
void UU02CollisionWorld::ResetLabDummies()
{
#if !UE_BUILD_SHIPPING
    if((!GetWorld()->GetMapName().EndsWith(TEXT("L_CharacterCombatLab"))&&!GetWorld()->GetMapName().EndsWith(TEXT("L_NetworkLab")))||GetWorld()->GetNetMode()==NM_Client)return;
    DrainAt(GetWorld()->GetTimeSeconds());
    for(TActorIterator<AU02LabDummy> It(GetWorld());It;++It)It->ResetLabCombat();
#endif
}
void UU02CollisionWorld::DrawVitalHUD()
{
    if(!GEngine)return;
    auto* PC=GetWorld()->GetFirstPlayerController();auto* Pawn=PC?Cast<AU01Character>(PC->GetPawn()):nullptr;
    if(!Pawn||!Pawn->IsLocallyControlled()||!Pawn->Vital)return;
    if(AU03Encounter::ForSubject(Pawn))return; // C2 information is selected per LocalPlayer, never auto-targeted on hit.
    const auto V=Pawn->Vital->GetSnapshot();GEngine->AddOnScreenDebugMessage(290010,.15f,V.bDead?FColor::Red:FColor::White,
        FString::Printf(TEXT("HP %d/%d | shield %d | %s"),V.HP,V.MaxHP,V.Shield,V.bDead?TEXT("DEFEATED - lab reset only"):TEXT("Playing")));
    if(auto* Target=HUDTarget.Get())if(auto* Vital=Target->FindComponentByClass<UU02VitalComponent>())
    {
        bool Visible=false;for(const auto& H:Hurts)if(auto* P=H.Component.Get())if(P->GetOwner()==Target)
            Visible|=Unobstructed(Feet(Pawn)+FVector(0,0,90),P->GetComponentLocation(),P->GetScaledSphereRadius());
        if(Visible)
        {
            const auto S=Vital->GetSnapshot();GEngine->AddOnScreenDebugMessage(290011,.15f,S.bDead?FColor::Red:FColor::Green,
                FString::Printf(TEXT("Target HP %d/%d | shield %d | %s"),S.HP,S.MaxHP,S.Shield,S.bDead?TEXT("DEFEATED"):TEXT("confirmed server")));
        }
        else GEngine->RemoveOnScreenDebugMessage(290011);
    }
    for(auto& S:Sources)if(S.Component==Pawn->Combat&&Pawn->Combat->GetCombatSnapshot().Phase==uint8(EPhase::Finished))
    {
        const auto Snap=Pawn->Combat->GetCombatSnapshot();
        if(Snap.ActionSequence&&(S.FeedbackAction!=Snap.ActionSequence||S.FeedbackLife!=Snap.LifeGeneration))
        {
            S.FeedbackAction=Snap.ActionSequence;S.FeedbackLife=Snap.LifeGeneration;
            FActionId Id{{Snap.PawnId,Snap.LifeGeneration},Snap.ActionSequence};
            const auto* Hit=DamageResults.FindByPredicate([&](const FConfirmedDamage& R){return R.Hit.Id.Action==Id;});
            GEngine->AddOnScreenDebugMessage(290012,1.2f,Hit?FColor::Green:FColor::Silver,Hit?FString::Printf(TEXT("CONFIRMED %d%s"),Hit->Result.Damage,Hit->Result.bCrit?TEXT(" CRIT"):TEXT("")):TEXT("MISS"));
        }
    }
}
namespace
{
FAutoConsoleCommandWithWorldAndArgs CritU02Fixture(TEXT("U02ECrit"),TEXT("Lab only: off / force / normal"),FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A,UWorld* W)
{if(!W||A.IsEmpty())return;auto* S=W->GetSubsystem<UU02CollisionWorld>();if(S)S->SetLabCritRoll(A[0]==TEXT("off")?1.-1.e-9:A[0]==TEXT("force")?0.:-1.);}));
FAutoConsoleCommandWithWorldAndArgs ResetU02DummyFixture(TEXT("U02EResetDummies"),TEXT("Lab only reset all dummy lives"),FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&,UWorld* W)
{if(W)if(auto* S=W->GetSubsystem<UU02CollisionWorld>())S->ResetLabDummies();}));
FAutoConsoleCommandWithWorldAndArgs ShieldU02Fixture(TEXT("U02EShield"),TEXT("Lab only dummy shield source capacity duration; source>0"),FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A,UWorld* W)
{
#if !UE_BUILD_SHIPPING
    if(!W||!W->GetMapName().EndsWith(TEXT("L_CharacterCombatLab"))||W->GetNetMode()==NM_Client||A.Num()!=3)return;
    auto* S=W->GetSubsystem<UU02CollisionWorld>();S->DrainAt(W->GetTimeSeconds());
    for(TActorIterator<AU02LabDummy> It(W);It;++It)It->Vital->AddFixtureShield(FCString::Strtoui64(*A[0],nullptr,10),FCString::Atoi(*A[1]),W->GetTimeSeconds()+FCString::Atod(*A[2]),W->GetTimeSeconds());
#endif
}));
}
