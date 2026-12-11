#pragma once

#include "CoreMinimal.h"
#include "U02/U02CollisionGeometry.h"

// Parameterized pure-C++ hit shapes for U06.01 (custom MeleeBox, MeleeCone, AoESphere/Cylinder, Swept Projectile).
// Does not modify U02::SphereAttackContact defaults.
namespace AnimeMMORPG::U06
{
ANIMEMMORPG_API FVector BoxCenterFromFeet(FVector Feet, double Yaw, FVector CenterFromFeetCm);

// Exact relative swept sphere vs oriented box (generalization of U02::SphereAttackContact).
ANIMEMMORPG_API U02::FContactRange SphereBoxContact(
    FVector Feet0, FVector Feet1, double LockedYaw,
    FVector CenterFromFeetCm, FVector HalfExtentsCm,
    FVector Center0, FVector Center1, double HurtRadius,
    double Lo, double Hi);

// Relative swept sphere vs vertical cylinder [CenterZ - HalfHeight, CenterZ + HalfHeight].
ANIMEMMORPG_API U02::FContactRange SphereCylinderContact(
    FVector Origin0, FVector Origin1, double RadiusCm, double HalfHeightCm,
    FVector Center0, FVector Center1, double HurtRadius,
    double Lo, double Hi);

// Relative swept sphere vs horizontal feet-based cone/arc sector [0, HeightCm] with half-angle HalfAngleDeg.
ANIMEMMORPG_API U02::FContactRange SphereConeContact(
    FVector Feet0, FVector Feet1, double LockedYaw,
    double RadiusCm, double HalfAngleDeg, double HeightCm,
    FVector Center0, FVector Center1, double HurtRadius,
    double Lo, double Hi);

// Exact earliest contact alpha in [0, 1] for two linearly moving spheres (Projectile vs Hurtbox).
ANIMEMMORPG_API TOptional<double> SweptSphereSphereContact(
    FVector A0, FVector A1, double RadiusA,
    FVector B0, FVector B1, double RadiusB);
}
