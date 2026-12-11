#include "U02VitalModel.h"
namespace AnimeMMORPG::U02
{
void FVitalModel::Expire(double Now) {Shields.RemoveAll([&](const FShield& S){return S.Deadline<=Now||S.Capacity<=0;});}
int32 FVitalModel::ShieldAt(double Now) const
{
    int64 Sum=0;for(const auto& S:Shields)if(S.Deadline>Now)Sum+=S.Capacity;return int32(FMath::Min<int64>(Sum,MAX_int32));
}
bool FVitalModel::AddShield(uint64 Source,int32 Capacity,double Deadline,double Now)
{
    if(bDead||!Source||Capacity<0||!FMath::IsFinite(Now)||!FMath::IsFinite(Deadline)||Deadline<=Now)return false;
    Expire(Now);Shields.RemoveAll([&](const FShield& S){return S.Source==Source;});
    if(Capacity>0)Shields.Add({Source,Capacity,Deadline});return true;
}
bool FVitalModel::Reset(uint64 NewGeneration,int32 NewMaxHP)
{
    if(NewGeneration<=Generation||NewMaxHP<=0)return false;
    Generation=NewGeneration;MaxHP=HP=NewMaxHP;bDead=false;DeathCount=0;Shields.Empty();return true;
}
int32 FVitalModel::Calculate(double Raw,double Attack,double Def,bool Crit,double Block)
{
    if(!FMath::IsFinite(Raw)||!FMath::IsFinite(Attack)||!FMath::IsFinite(Def)||!FMath::IsFinite(Block)||Raw<0||Attack<0||Def<0||Block<0||Block>1)return -1;
    const double Value=Raw*Attack*(100./(100.+Def))*(Crit?1.5:1.)*Block;
    if(!FMath::IsFinite(Value)||Value>MAX_int32-.5)return -1;
    return int32(FMath::FloorToDouble(Value+.5));
}
int32 FVitalModel::Heal(int32 Amount,double Now)
{
    if(bDead||HP<=0||Amount<=0||!FMath::IsFinite(Now))return 0;
    const int32 Before=HP;
    HP=FMath::Min(MaxHP,HP+Amount);
    return HP-Before;
}
FDamageResult FVitalModel::Apply(double Raw,double Attack,double Roll,double Now,double Block)
{
    return ApplyWithModifiers(Raw,Attack,Roll,Now,Block,.05,0.);
}
FDamageResult FVitalModel::ApplyWithModifiers(double Raw,double Attack,double Roll,double Now,double Block,double CritChance,double DefenseBonus)
{
    FDamageResult R;if(bDead||HP<=0||!FMath::IsFinite(Now)||!FMath::IsFinite(Roll)||Roll<0||Roll>=1||!FMath::IsFinite(CritChance)||!FMath::IsFinite(DefenseBonus))return R;
    const double EffectiveDef=FMath::Max(0.,Defense+DefenseBonus);
    const double ClampedCrit=FMath::Clamp(CritChance,0.,1.);
    const bool bCrit=Roll<ClampedCrit;
    const int32 Damage=Calculate(Raw,Attack,EffectiveDef,bCrit,Block);if(Damage<0)return R;
    Expire(Now);Shields.Sort([](const FShield& A,const FShield& B){return A.Deadline==B.Deadline?A.Source<B.Source:A.Deadline<B.Deadline;});
    R.bApplied=true;R.bCrit=bCrit;R.Damage=Damage;R.BeforeHP=HP;int32 Remaining=Damage;
    for(auto& S:Shields)
    {
        if(!Remaining)break;const int32 Take=FMath::Min(Remaining,S.Capacity);if(!Take)continue;
        S.Capacity-=Take;Remaining-=Take;R.Absorbed+=Take;R.ShieldOrder.Add(S.Source);
    }
    R.HPDamage=FMath::Min(HP,Remaining);HP-=R.HPDamage;R.AfterHP=HP;Expire(Now);
    if(HP==0){bDead=true;++DeathCount;R.bDied=true;}return R;
}
FDamageResult FVitalModel::ApplyDoT(double Raw,double Attack,double Now,double DefenseBonus)
{
    // DoT ignores block after application, cannot crit, still absorbs through shields.
    return ApplyWithModifiers(Raw,Attack,0.5,Now,1.,0.,DefenseBonus);
}
}
