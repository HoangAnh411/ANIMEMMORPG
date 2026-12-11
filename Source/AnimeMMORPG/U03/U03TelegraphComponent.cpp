#include "U03TelegraphComponent.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "MeshElementCollector.h"
#include "SceneManagement.h"

namespace {
class FU03TelegraphProxy final : public FPrimitiveSceneProxy
{
    const TArray<FU03TelegraphSegment> Segments;
public:
    explicit FU03TelegraphProxy(const UU03TelegraphComponent* C):FPrimitiveSceneProxy(C),Segments(C->GetSegments()){bWillEverBeLit=false;}
    SIZE_T GetTypeHash() const override {static size_t Type;return reinterpret_cast<size_t>(&Type);}
    uint32 GetMemoryFootprint() const override {return sizeof(*this)+Segments.GetAllocatedSize();}
    FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
    {FPrimitiveViewRelevance R;R.bDrawRelevance=IsShown(View);R.bDynamicRelevance=true;R.bNormalTranslucency=true;R.bSeparateTranslucency=true;return R;}
    void GetDynamicMeshElements(const TArray<const FSceneView*>& Views,const FSceneViewFamily&,uint32 VisibilityMap,FMeshElementCollector& Collector) const override
    {
        for(int32 V=0;V<Views.Num();++V)if(VisibilityMap&(1<<V))
            for(const auto& S:Segments)
                // Regular world PDI, SDPG_World, zero depth bias, no screen-space
                // or depth-test bypass. Occluded portions are rejected per pixel.
                Collector.GetPDI(V)->DrawLine(S.A,S.B,FLinearColor::White,SDPG_World,S.Width,0,false);
    }
};
}
UU03TelegraphComponent::UU03TelegraphComponent()
{
    PrimaryComponentTick.bCanEverTick=false;SetCollisionEnabled(ECollisionEnabled::NoCollision);SetGenerateOverlapEvents(false);SetCanEverAffectNavigation(false);
    CastShadow=false;bUseAsOccluder=false;
}
TArray<FU03TelegraphSegment> UU03TelegraphComponent::SwordSegments(FVector Feet,double Yaw,float Width)
{
    const FRotator R(0,Yaw,0);FVector V[8];TArray<FU03TelegraphSegment> Out;
    for(int32 I=0;I<8;++I)V[I]=Feet+R.RotateVector(FVector((I&1)?200:0,(I&2)?60:-60,(I&4)?180:0));
    for(int32 I=0;I<8;++I)for(int32 Bit:{1,2,4})if(!(I&Bit))Out.Add({V[I],V[I|Bit],Width});
    const FVector A=Feet+FVector(0,0,190),B=A+R.Vector()*180;
    Out.Add({A,B,2});Out.Add({B,B-R.RotateVector(FVector(25,15,0)),2});Out.Add({B,B-R.RotateVector(FVector(25,-15,0)),2});return Out;
}
TArray<FU03TelegraphSegment> UU03TelegraphComponent::BoxSegments(FVector Feet,double Yaw,FVector CenterFromFeetCm,FVector HalfExtentsCm,float Width,bool bDoubleFrame)
{
    const FRotator R(0,Yaw,0);TArray<FU03TelegraphSegment> Out;
    auto EmitBox=[&](FVector Half,float W)
    {
        FVector V[8];
        for(int32 I=0;I<8;++I)
        {
            const FVector Local=CenterFromFeetCm+FVector((I&1)?Half.X:-Half.X,(I&2)?Half.Y:-Half.Y,(I&4)?Half.Z:-Half.Z);
            V[I]=Feet+R.RotateVector(Local);
        }
        for(int32 I=0;I<8;++I)for(int32 Bit:{1,2,4})if(!(I&Bit))Out.Add({V[I],V[I|Bit],W});
        if(bDoubleFrame && W==Width)
        {
            // Non-color-only unblockable X diagonals on top and bottom faces
            Out.Add({V[4],V[7],W});Out.Add({V[5],V[6],W});
            Out.Add({V[0],V[3],W});Out.Add({V[1],V[2],W});
        }
    };
    EmitBox(HalfExtentsCm,Width);
    if(bDoubleFrame)EmitBox(FVector(HalfExtentsCm.X*0.85,HalfExtentsCm.Y*0.85,HalfExtentsCm.Z),Width);
    const FVector A=Feet+FVector(0,0,CenterFromFeetCm.Z+HalfExtentsCm.Z+10.),B=A+R.Vector()*FMath::Max(120.,HalfExtentsCm.X*1.6);
    Out.Add({A,B,2});Out.Add({B,B-R.RotateVector(FVector(25,15,0)),2});Out.Add({B,B-R.RotateVector(FVector(25,-15,0)),2});
    return Out;
}
TArray<FU03TelegraphSegment> UU03TelegraphComponent::ConeSegments(FVector Feet,double Yaw,double RadiusCm,double HalfAngleDeg,double HeightCm,float Width,bool bDoubleFrame)
{
    const FRotator R(0,Yaw,0);TArray<FU03TelegraphSegment> Out;
    const int32 Steps=12;
    auto EmitArc=[&](double Rad,double Z0,double Z1,float W)
    {
        const FVector Origin0=Feet+FVector(0,0,Z0),Origin1=Feet+FVector(0,0,Z1);
        FVector Prev0=FVector::ZeroVector,Prev1=FVector::ZeroVector;
        for(int32 I=0;I<=Steps;++I)
        {
            const double Alpha=double(I)/double(Steps);
            const double AngRad=FMath::DegreesToRadians(-HalfAngleDeg+2.*HalfAngleDeg*Alpha);
            const FVector Local(FMath::Cos(AngRad)*Rad,FMath::Sin(AngRad)*Rad,0.);
            const FVector P0=Origin0+R.RotateVector(Local);
            const FVector P1=Origin1+R.RotateVector(Local);
            if(I==0||I==Steps)
            {
                Out.Add({Origin0,P0,W});Out.Add({Origin1,P1,W});Out.Add({P0,P1,W});
            }
            if(I>0)
            {
                Out.Add({Prev0,P0,W});Out.Add({Prev1,P1,W});
                if(I%4==0)Out.Add({P0,P1,W});
            }
            Prev0=P0;Prev1=P1;
        }
    };
    EmitArc(RadiusCm,5.,HeightCm,Width);
    if(bDoubleFrame)EmitArc(RadiusCm*0.85,5.,HeightCm,Width);
    return Out;
}
TArray<FU03TelegraphSegment> UU03TelegraphComponent::LineWarningSegments(FVector Origin,FVector Direction,double LengthCm,float Width)
{
    TArray<FU03TelegraphSegment> Out;
    const FVector Dir=Direction.IsNearlyZero()?FVector::ForwardVector:Direction.GetSafeNormal();
    const FVector End=Origin+Dir*FMath::Max(10.,LengthCm);
    const FVector Side=FVector::CrossProduct(Dir,FVector::UpVector).GetSafeNormal()*8.;
    Out.Add({Origin,End,Width});
    Out.Add({Origin+Side,End+Side,FMath::Max(1.f,Width*0.6f)});
    Out.Add({Origin-Side,End-Side,FMath::Max(1.f,Width*0.6f)});
    return Out;
}
TArray<FU03TelegraphSegment> UU03TelegraphComponent::CircleSegments(FVector Center,double RadiusCm,double HeightCm,float Width,bool bDashed,bool bMarkX)
{
    TArray<FU03TelegraphSegment> Out;
    const int32 Steps=24;
    const double Z0=Center.Z+5.,Z1=Center.Z+FMath::Max(10.,HeightCm);
    for(int32 I=0;I<Steps;++I)
    {
        if(bDashed&&(I%2==1))continue;
        const double A0=2.*PI*double(I)/double(Steps),A1=2.*PI*double(I+1)/double(Steps);
        const FVector P0(Center.X+FMath::Cos(A0)*RadiusCm,Center.Y+FMath::Sin(A0)*RadiusCm,Z0);
        const FVector P1(Center.X+FMath::Cos(A1)*RadiusCm,Center.Y+FMath::Sin(A1)*RadiusCm,Z0);
        Out.Add({P0,P1,Width});
        if(HeightCm>20.&&!bDashed)
        {
            const FVector Q0(P0.X,P0.Y,Z1),Q1(P1.X,P1.Y,Z1);
            Out.Add({Q0,Q1,Width});
            if(I%6==0)Out.Add({P0,Q0,Width});
        }
    }
    if(bMarkX)
    {
        const double R=RadiusCm*0.65;
        Out.Add({FVector(Center.X-R,Center.Y-R,Z0),FVector(Center.X+R,Center.Y+R,Z0),Width});
        Out.Add({FVector(Center.X-R,Center.Y+R,Z0),FVector(Center.X+R,Center.Y-R,Z0),Width});
    }
    return Out;
}
void UU03TelegraphComponent::SetSegments(TArray<FU03TelegraphSegment> In)
{if(Segments==In)return;Segments=MoveTemp(In);UpdateBounds();MarkRenderStateDirty();}
FPrimitiveSceneProxy* UU03TelegraphComponent::CreateSceneProxy()
{return Segments.IsEmpty()?nullptr:new FU03TelegraphProxy(this);}
FBoxSphereBounds UU03TelegraphComponent::CalcBounds(const FTransform&) const
{FBox Box(ForceInit);for(const auto& S:Segments){Box+=S.A;Box+=S.B;}return Box.IsValid?FBoxSphereBounds(Box.ExpandBy(5)):FBoxSphereBounds(FVector::ZeroVector,FVector(1),1);}
