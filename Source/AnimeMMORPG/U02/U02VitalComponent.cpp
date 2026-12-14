#include "U02VitalComponent.h"
#include "U03/U03Encounter.h"
#include "U06/U06SparringArena.h"
#include "U09/U09DungeonActors.h"
#include "U02LabDummy.h"
#include "U02CombatComponent.h"
#include "U02CollisionWorld.h"
#include "U01/U01Character.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
using namespace AnimeMMORPG::U02;
UU02VitalComponent::UU02VitalComponent() {SetIsReplicatedByDefault(true);}
void UU02VitalComponent::BeginPlay()
{
    Super::BeginPlay();if(!GetOwner()->HasAuthority())return;
    State.MaxHP=State.HP=(Cast<AU02LabDummy>(GetOwner())||Cast<AU03Monster>(GetOwner()))?600:1000;Publish(GetWorld()->GetTimeSeconds());
}
void UU02VitalComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(UU02VitalComponent,Snapshot);}
FLifeId UU02VitalComponent::GetLife() const
{
    if(const auto* C=Cast<AU01Character>(GetOwner()))return {C->NetworkPawnId,C->Combat->GetCombatSnapshot().LifeGeneration};
    if(const auto* D=Cast<AU02LabDummy>(GetOwner()))return {D->NetworkPawnId,D->LifeGeneration};
    if(const auto* Core=Cast<AU09DungeonCoreActor>(GetOwner()))return {Core->NetworkPawnId,Core->LifeGeneration};
    return {};
}
bool UU02VitalComponent::IsAlive(FLifeId Life) const
{return GetOwner()->HasAuthority()&&!GetOwner()->IsActorBeingDestroyed()&&GetLife()==Life&&State.Generation==Life.Generation&&!State.bDead&&State.HP>0;}
void UU02VitalComponent::ConfigureAuthorityStats(int32 NewMaxHP,double NewAttackFactor,double NewDefense,double NewBaseCritChance,bool bKeepHealthRatio)
{
    if(!GetOwner()||!GetOwner()->HasAuthority())return;
    const int32 OldMax=State.MaxHP;
    State.MaxHP=FMath::Max(1,NewMaxHP);
    State.AttackFactor=FMath::IsFinite(NewAttackFactor)?FMath::Max(0.,NewAttackFactor):1.;
    State.Defense=FMath::IsFinite(NewDefense)?FMath::Max(0.,NewDefense):0.;
    State.BaseCritChance=FMath::IsFinite(NewBaseCritChance)?FMath::Clamp(NewBaseCritChance,0.,0.95):0.05;
    if(!State.bDead)
    {
        if(bKeepHealthRatio&&OldMax>0)
            State.HP=FMath::Clamp(FMath::RoundToInt(double(State.HP)*double(State.MaxHP)/double(OldMax)),1,State.MaxHP);
        else
            State.HP=State.MaxHP;
    }
    else
    {
        State.HP=0;
    }
    Publish(GetWorld()?GetWorld()->GetTimeSeconds():0.);
}
FDamageResult UU02VitalComponent::ApplyResolved(const FHitCandidate& Hit,double Attack,double Roll,double BlockFactor)
{
    return ApplyResolvedModified(Hit,Attack,Roll,BlockFactor,.05,0.,nullptr);
}
FDamageResult UU02VitalComponent::ApplyResolvedModified(const FHitCandidate& Hit,double Attack,double Roll,double BlockFactor,double CritChance,double DefenseBonus,AActor* SourceActor)
{
    if(!IsAlive(Hit.Id.Target))return {};
    auto R=State.ApplyWithModifiers(Hit.RawDamage,Attack,Roll,Hit.TimestampSeconds,BlockFactor,CritChance,DefenseBonus);
    if(!R.bApplied)return R;
    Publish(Hit.TimestampSeconds);
    OnAuthorityDamageApplied.Broadcast(SourceActor,GetOwner(),R,Hit.TimestampSeconds);
    if(R.bDied)
    {
        // Ledger invalidation happens synchronously BEFORE the next sorted event.
        GetWorld()->GetSubsystem<UU02CollisionWorld>()->MarkDead(Hit.Id.Target);
        if(auto* C=Cast<AU01Character>(GetOwner()))C->Combat->HandleDefeat(Hit.TimestampSeconds);
        if(auto* E=AU03Encounter::ForSubject(GetOwner()))E->ConfirmDefeat(GetOwner(),Hit.TimestampSeconds);
        if(auto* S=AU06SparringArena::ForSubject(GetOwner()))S->ConfirmDefeat(GetOwner(),Hit.TimestampSeconds);
        OnAuthorityDefeated.Broadcast(GetOwner(),SourceActor,Hit.TimestampSeconds);
    }
    if(auto* C=Cast<AU01Character>(GetOwner()))if(R.Damage>0)C->GetU01Movement()->SetMotorLock(EU01MotorLock::Interacting,false);
    Publish(Hit.TimestampSeconds);return R;
}
FDamageResult UU02VitalComponent::ApplyResolvedDoT(double Raw,double Attack,double Now,double DefenseBonus,AActor* SourceActor)
{
    const auto Life=GetLife();
    if(!IsAlive(Life))return {};
    auto R=State.ApplyDoT(Raw,Attack,Now,DefenseBonus);
    if(!R.bApplied)return R;
    Publish(Now);
    OnAuthorityDamageApplied.Broadcast(SourceActor,GetOwner(),R,Now);
    if(R.bDied)
    {
        GetWorld()->GetSubsystem<UU02CollisionWorld>()->MarkDead(Life);
        if(auto* C=Cast<AU01Character>(GetOwner()))C->Combat->HandleDefeat(Now);
        if(auto* E=AU03Encounter::ForSubject(GetOwner()))E->ConfirmDefeat(GetOwner(),Now);
        if(auto* S=AU06SparringArena::ForSubject(GetOwner()))S->ConfirmDefeat(GetOwner(),Now);
        OnAuthorityDefeated.Broadcast(GetOwner(),SourceActor,Now);
    }
    if(auto* C=Cast<AU01Character>(GetOwner()))if(R.Damage>0)C->GetU01Movement()->SetMotorLock(EU01MotorLock::Interacting,false);
    Publish(Now);return R;
}
int32 UU02VitalComponent::ApplyHeal(int32 Amount,double Now)
{
    if(!GetOwner()->HasAuthority()||State.bDead)return 0;
    const int32 Healed=State.Heal(Amount,Now);
    if(Healed>0)Publish(Now);
    return Healed;
}
bool UU02VitalComponent::AddSkillShield(uint64 Source,int32 Capacity,double Deadline,double Now)
{
    if(!GetOwner()->HasAuthority()||!State.AddShield(Source,Capacity,Deadline,Now))return false;
    Publish(Now);return true;
}
void UU02VitalComponent::ClearShieldsForBuildSwitch(double Now)
{
    if(!GetOwner()->HasAuthority())return;
    State.ClearAllShields();
    Publish(Now);
}
void UU02VitalComponent::Publish(double Now)
{
    Snapshot.HP=State.HP;Snapshot.MaxHP=State.MaxHP;Snapshot.Shield=State.ShieldAt(Now);Snapshot.Generation=State.Generation;Snapshot.bDead=State.bDead;Snapshot.DeathCount=State.DeathCount;
    GetOwner()->ForceNetUpdate();
}
void UU02VitalComponent::Refresh(double Now)
{if(GetOwner()->HasAuthority()){State.Expire(Now);if(Snapshot.Shield!=State.ShieldAt(Now))Publish(Now);}}
bool UU02VitalComponent::ReviveAtFractionAuthority(uint64 NewGeneration,double HealthFraction,double Now)
{
    if(!GetOwner()||!GetOwner()->HasAuthority()||State.MaxHP<=0)return false;
    if(NewGeneration>State.Generation)
    {
        if(!State.Reset(NewGeneration,State.MaxHP))return false;
    }
    else if(NewGeneration<State.Generation||State.bDead)
    {
        return false;
    }
    const double ClampedFrac=FMath::Clamp(HealthFraction,0.01,1.0);
    State.HP=FMath::Clamp(FMath::RoundToInt(double(State.MaxHP)*ClampedFrac),1,State.MaxHP);
    Publish(Now);
    if(auto* C=Cast<AU01Character>(GetOwner()))C->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated,false);
    return true;
}
bool UU02VitalComponent::ResetLabCombat(uint64 Generation)
{
    if(!GetOwner()->HasAuthority()||!State.Reset(Generation,State.MaxHP))return false;
    Publish(GetWorld()->GetTimeSeconds());
    if(auto* C=Cast<AU01Character>(GetOwner()))C->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated,false);return true;
}
bool UU02VitalComponent::AddFixtureShield(uint64 Source,int32 Capacity,double Deadline,double Now)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    if(!GetOwner()->HasAuthority()||!State.AddShield(Source,Capacity,Deadline,Now))return false;Publish(Now);return true;
#endif
}
TSharedRef<FJsonObject> UU02VitalComponent::GetDiagnostics() const
{
    auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("hp"),Snapshot.HP);J->SetNumberField(TEXT("maxHP"),Snapshot.MaxHP);J->SetNumberField(TEXT("shield"),Snapshot.Shield);J->SetNumberField(TEXT("lifeGeneration"),Snapshot.Generation);J->SetBoolField(TEXT("dead"),Snapshot.bDead);J->SetNumberField(TEXT("deathCount"),Snapshot.DeathCount);return J;
}

void UU02VitalComponent::OnRep_Snapshot()
{if(auto* C=Cast<AU01Character>(GetOwner()))C->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated,Snapshot.bDead);}
