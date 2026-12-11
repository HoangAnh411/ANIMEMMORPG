#include "U06CombatGeometry.h"

namespace AnimeMMORPG::U06
{
FVector BoxCenterFromFeet(FVector Feet, double Yaw, FVector CenterFromFeetCm)
{
    return Feet + FRotator(0., Yaw, 0.).Quaternion().GetNormalized().RotateVector(CenterFromFeetCm);
}

U02::FContactRange SphereBoxContact(
    FVector F0, FVector F1, double Yaw,
    FVector CenterFromFeetCm, FVector HalfExtentsCm,
    FVector C0, FVector C1, double R, double Lo, double Hi)
{
    U02::FContactRange Out;
    if (R < 0. || !FMath::IsFinite(R) || Lo > Hi || HalfExtentsCm.X <= 0. || HalfExtentsCm.Y <= 0. || HalfExtentsCm.Z <= 0.) return Out;
    const FQuat Q = FRotator(0., Yaw, 0.).Quaternion().GetNormalized();
    const FVector P = Q.UnrotateVector(C0 - BoxCenterFromFeet(F0, Yaw, CenterFromFeetCm));
    const FVector V = Q.UnrotateVector((C1 - C0) - (F1 - F0));
    const FVector H(HalfExtentsCm.X + 1.e-7, HalfExtentsCm.Y + 1.e-7, HalfExtentsCm.Z + 1.e-7);
    TArray<double> Cuts{Lo, Hi};
    for (int32 I = 0; I < 3; ++I)
        if (V[I] != 0.)
            for (double Sign : {-1., 1.})
            {
                const double T = (Sign * H[I] - P[I]) / V[I];
                if (T > Lo && T < Hi) Cuts.Add(T);
            }
    Cuts.Sort();
    double First = TNumericLimits<double>::Max(), Last = -First;
    auto Inside = [&](double T)
    {
        const FVector X = P + V * T;
        double D = 0.;
        for (int32 I = 0; I < 3; ++I) D += FMath::Square(FMath::Max(0., FMath::Abs(X[I]) - H[I]));
        return D <= R * R;
    };
    for (double T : Cuts) if (Inside(T)) { First = FMath::Min(First, T); Last = FMath::Max(Last, T); }
    for (int32 K = 1; K < Cuts.Num(); ++K)
    {
        double A = Cuts[K - 1], B = Cuts[K], M = (A + B) * 0.5;
        double AA = 0., BB = 0., CC = -R * R;
        for (int32 I = 0; I < 3; ++I)
        {
            const double X = P[I] + V[I] * M;
            if (FMath::Abs(X) <= H[I]) continue;
            const double Offset = P[I] - (X < 0. ? -H[I] : H[I]);
            AA += V[I] * V[I];
            BB += 2. * Offset * V[I];
            CC += Offset * Offset;
        }
        if (AA == 0.) { if (CC > 0.) continue; }
        else
        {
            const double Disc = BB * BB - 4. * AA * CC;
            if (Disc < 0.) continue;
            const double S = FMath::Sqrt(Disc);
            const double X = (-BB - S) / (2. * AA), Y = (-BB + S) / (2. * AA);
            A = FMath::Max(A, X);
            B = FMath::Min(B, Y);
            if (A > B) continue;
        }
        First = FMath::Min(First, A);
        Last = FMath::Max(Last, B);
    }
    if (First <= Last) { Out.bHit = true; Out.Begin = First; Out.End = Last; }
    return Out;
}

U02::FContactRange SphereCylinderContact(
    FVector O0, FVector O1, double RadiusCm, double HalfHeightCm,
    FVector C0, FVector C1, double HurtRadius, double Lo, double Hi)
{
    U02::FContactRange Out;
    if (RadiusCm <= 0. || HalfHeightCm <= 0. || HurtRadius < 0. || Lo > Hi) return Out;
    const FVector P = C0 - O0;
    const FVector V = (C1 - C0) - (O1 - O0);
    const double SumR = RadiusCm + HurtRadius + 1.e-7;
    const double SumZ = HalfHeightCm + HurtRadius + 1.e-7;

    // 1. Z interval where |Pz + Vz * t| <= SumZ
    double ZLo = Lo, ZHi = Hi;
    if (FMath::Abs(V.Z) < 1.e-12)
    {
        if (FMath::Abs(P.Z) > SumZ) return Out;
    }
    else
    {
        double T1 = (-SumZ - P.Z) / V.Z;
        double T2 = (SumZ - P.Z) / V.Z;
        if (T1 > T2) Swap(T1, T2);
        ZLo = FMath::Max(ZLo, T1);
        ZHi = FMath::Min(ZHi, T2);
        if (ZLo > ZHi) return Out;
    }

    // 2. XY circle intersection: (Px + Vx*t)^2 + (Py + Vy*t)^2 <= SumR^2
    const double AA = V.X * V.X + V.Y * V.Y;
    const double BB = 2. * (P.X * V.X + P.Y * V.Y);
    const double CC = P.X * P.X + P.Y * P.Y - SumR * SumR;
    double RLo = ZLo, RHi = ZHi;
    if (AA < 1.e-12)
    {
        if (CC > 0.) return Out;
    }
    else
    {
        const double Disc = BB * BB - 4. * AA * CC;
        if (Disc < 0.) return Out;
        const double S = FMath::Sqrt(Disc);
        RLo = FMath::Max(RLo, (-BB - S) / (2. * AA));
        RHi = FMath::Min(RHi, (-BB + S) / (2. * AA));
        if (RLo > RHi) return Out;
    }

    // 3. Refine corner distance when |z| > HalfHeightCm (sphere vs cylinder cap edge)
    auto ExactInside = [&](double T)
    {
        const FVector X = P + V * T;
        const double Radial = FMath::Max(0., FMath::Sqrt(X.X * X.X + X.Y * X.Y) - RadiusCm);
        const double Axial = FMath::Max(0., FMath::Abs(X.Z) - HalfHeightCm);
        return Radial * Radial + Axial * Axial <= (HurtRadius + 1.e-7) * (HurtRadius + 1.e-7);
    };

    if (ExactInside(RLo) && ExactInside(RHi))
    {
        Out.bHit = true; Out.Begin = RLo; Out.End = RHi;
        return Out;
    }

    constexpr int32 Samples = 64;
    double First = TNumericLimits<double>::Max(), Last = -First;
    for (int32 I = 0; I <= Samples; ++I)
    {
        const double T = FMath::Lerp(RLo, RHi, double(I) / Samples);
        if (ExactInside(T)) { First = FMath::Min(First, T); Last = FMath::Max(Last, T); }
    }
    if (First <= Last)
    {
        // Binary refine entry edge
        if (First > RLo)
        {
            double A = FMath::Max(RLo, First - (RHi - RLo) / Samples), B = First;
            for (int32 K = 0; K < 48; ++K) { const double M = 0.5 * (A + B); if (ExactInside(M)) B = M; else A = M; }
            First = B;
        }
        Out.bHit = true; Out.Begin = First; Out.End = Last;
    }
    return Out;
}

U02::FContactRange SphereConeContact(
    FVector F0, FVector F1, double Yaw,
    double RadiusCm, double HalfAngleDeg, double HeightCm,
    FVector C0, FVector C1, double HurtRadius, double Lo, double Hi)
{
    U02::FContactRange Out;
    if (RadiusCm <= 0. || HalfAngleDeg <= 0. || HeightCm <= 0. || HurtRadius < 0. || Lo > Hi) return Out;
    const FVector Mid0 = F0 + FVector(0., 0., HeightCm * 0.5);
    const FVector Mid1 = F1 + FVector(0., 0., HeightCm * 0.5);
    const auto Cyl = SphereCylinderContact(Mid0, Mid1, RadiusCm, HeightCm * 0.5, C0, C1, HurtRadius, Lo, Hi);
    if (!Cyl.bHit) return Out;
    if (HalfAngleDeg >= 180.) return Cyl;

    const FQuat Q = FRotator(0., Yaw, 0.).Quaternion().GetNormalized();
    const FVector P = Q.UnrotateVector(C0 - Mid0);
    const FVector V = Q.UnrotateVector((C1 - C0) - (Mid1 - Mid0));
    const double HalfRad = FMath::DegreesToRadians(HalfAngleDeg);
    const double CosHalf = FMath::Cos(HalfRad);
    const double SinHalf = FMath::Sin(HalfRad);

    // Closest point from 2D point (x,y) to circular sector of radius RadiusCm, [-HalfRad, +HalfRad]
    auto SectorHit = [&](double T)
    {
        const FVector X = P + V * T;
        const double Axial = FMath::Max(0., FMath::Abs(X.Z) - HeightCm * 0.5);
        if (Axial > HurtRadius + 1.e-7) return false;
        const double LenSq = X.X * X.X + X.Y * X.Y;
        const double Len = FMath::Sqrt(LenSq);
        if (Len <= HurtRadius + 1.e-7) return Axial * Axial <= (HurtRadius + 1.e-7) * (HurtRadius + 1.e-7);
        double Dist2D = 0.;
        if (X.X >= Len * CosHalf)
        {
            Dist2D = FMath::Max(0., Len - RadiusCm);
        }
        else
        {
            // Distance to the two boundary rays of length RadiusCm: (CosHalf, ±SinHalf)
            const double AbsY = FMath::Abs(X.Y);
            const double Proj = FMath::Clamp(X.X * CosHalf + AbsY * SinHalf, 0., RadiusCm);
            const double DX = X.X - Proj * CosHalf;
            const double DY = AbsY - Proj * SinHalf;
            Dist2D = FMath::Sqrt(DX * DX + DY * DY);
        }
        return Dist2D * Dist2D + Axial * Axial <= (HurtRadius + 1.e-7) * (HurtRadius + 1.e-7);
    };

    constexpr int32 Samples = 64;
    double First = TNumericLimits<double>::Max(), Last = -First;
    for (int32 I = 0; I <= Samples; ++I)
    {
        const double T = FMath::Lerp(Cyl.Begin, Cyl.End, double(I) / Samples);
        if (SectorHit(T)) { First = FMath::Min(First, T); Last = FMath::Max(Last, T); }
    }
    if (First <= Last)
    {
        if (First > Cyl.Begin)
        {
            double A = FMath::Max(Cyl.Begin, First - (Cyl.End - Cyl.Begin) / Samples), B = First;
            for (int32 K = 0; K < 48; ++K) { const double M = 0.5 * (A + B); if (SectorHit(M)) B = M; else A = M; }
            First = B;
        }
        Out.bHit = true; Out.Begin = First; Out.End = Last;
    }
    return Out;
}

TOptional<double> SweptSphereSphereContact(FVector A0, FVector A1, double RadiusA, FVector B0, FVector B1, double RadiusB)
{
    const double SumR = RadiusA + RadiusB;
    if (SumR < 0. || !FMath::IsFinite(SumR)) return {};
    const FVector Rel0 = A0 - B0;
    const FVector RelV = (A1 - A0) - (B1 - B0);
    const double C = Rel0.SizeSquared() - SumR * SumR;
    if (C <= 0.) return 0.;
    const double AA = RelV.SizeSquared();
    const double BB = FVector::DotProduct(Rel0, RelV);
    if (AA <= 0. || BB >= 0.) return {};
    const double Disc = BB * BB - AA * C;
    if (Disc < 0.) return {};
    const double Alpha = (-BB - FMath::Sqrt(Disc)) / AA;
    return (Alpha >= 0. && Alpha <= 1.) ? TOptional<double>(Alpha) : TOptional<double>();
}
}
