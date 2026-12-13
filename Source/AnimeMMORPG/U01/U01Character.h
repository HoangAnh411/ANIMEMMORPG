#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "U01MotorPolicy.h"
#include "U07/U07PersistenceTypes.h"
#include "U01Character.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UU02CombatComponent;
class UU02VitalComponent;
class UU08PlayerProgressComponent;

enum class EU01MotorLock : uint8 { Control = 1, Interacting = 2, Defeated = 4, Combat = 8 };

class FSavedMove_U01;
UCLASS()
class ANIMEMMORPG_API UU01CharacterMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    virtual bool ClientUpdatePositionAfterServerUpdate() override;
    int32 CorrectionCount=0;
    float ProbeSpeed=0;
    void SetControlLocked(bool bLocked);
    void SetMotorLock(EU01MotorLock Reason, bool bEnabled);
    bool IsMotorLocked() const { return GetLockMask() != 0; }
    uint8 GetLockMask() const { return LockMask | (bCombatAuthorityLocked ? uint8(EU01MotorLock::Combat) : 0) | (bEncounterControlLocked?uint8(EU01MotorLock::Control):0); }
    void ApplyEncounterControlAuthority(bool Locked);
    void ApplyCombatAuthority(bool bLocked, bool bYawLocked, double YawDegrees);
    void ApplyFeintAuthority(bool Locked) { bFeintAuthority=Locked;if(Locked){bSprintRequested=false;JumpWindow.ClearInput();} }
    void ApplyDefenseAuthority(bool Guard,double Slow) { bGuardAuthority=Guard;SlowAuthority=Slow;if(Guard)JumpWindow.ClearInput(); }
    void SetMonsterBaseSpeedAuthority(double InSpeedCmPerSec) { MonsterBaseSpeedCmPerSec = FMath::Clamp(InSpeedCmPerSec, 50., 900.); }
    void ApplyU06MovementAuthority(double SpeedMult,bool bReload,bool bAim,double CastMoveMult)
    {
        SkillSpeedMultAuthority=FMath::Clamp(SpeedMult,0.2,1.4);
        bReloadAuthority=bReload;bAimAuthority=bAim;
        CastMoveSpeedMultAuthority=FMath::Clamp(CastMoveMult,0.,1.);
        if(bReload||bAim){bSprintRequested=false;JumpWindow.ClearInput();}
    }
    void SetSprintRequested(bool bRequested) { bSprintRequested = bRequested && !IsMotorLocked() && !bFeintAuthority; }
    bool IsSprinting() const;
    virtual float GetMaxSpeed() const override;
    virtual void PerformMovement(float DeltaSeconds) override;
    virtual void PhysicsRotation(float DeltaSeconds) override;
    virtual void StartFalling(int32 Iterations, float RemainingTime, float TimeTick, const FVector& Delta, const FVector& SubLocation) override;
    virtual void ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations) override;
    virtual void SetPostLandedPhysics(const FHitResult& Hit) override;
    void ObserveMovementMode(EMovementMode PreviousMode);
    bool TryJump(double Now, float DeltaSeconds);
    void PressJump(double Now) { if (!IsMotorLocked()&&!bGuardAuthority&&!bFeintAuthority) JumpWindow.Press(Now); }
    void ReleaseJump() { JumpWindow.Release(); }
    bool CanUseCoyote(double Now) const { return !IsMotorLocked() && JumpWindow.HasCoyote(Now); }
    bool HasBufferedJump(double Now) const { return JumpWindow.HasBuffer(Now); }
    double GetMotorTimeSeconds() const { return SimulationSeconds; }
    void ResetFixtureState();
    void ResetEncounterMotor();
    // Authority-only swept walking preview. Deferred transforms/overlaps are reverted;
    // only CommitDodge moves the actor, at the world resolver's selected event time.
    void PlanDodge(double Begin,double End,FVector Direction,uint64 Life,uint64 Sequence,const TArray<AActor*>& BatchPawns={});
    void PlanAuthorityMotion(double Begin,double End,FVector Direction,double SpeedCmPerSec,uint64 Life,uint64 Sequence,const TArray<AActor*>& BatchPawns={});
    void CommitDodge(double At);
    void CommitAuthorityMotion(double At,uint64 ExpectedLife,uint64 ExpectedSequence,bool bEndEvent=false);
    bool HasDodgePlan() const { return bDodgePlan; }
    FVector DodgeOffsetAt(double At) const;
    FVector DodgePlanOrigin() const { return PlanOrigin; }
    FVector DodgePositionAt(double At) const;
    double NextDodgePathBoundary(double At,double Through) const;
    bool ClipDodgePath(double At);
    bool CanClipDodgePath(double At) const { return bDodgePlan&&At<PlanClip; }
    void InvalidateDodgePath() { bDodgePlan=false; }
    bool DodgeLostGround() const { return bDodgeLostGround; }
    bool DodgeBlocked() const { return bDodgeBlocked; }
    bool IsDodgePreview() const { return bPreviewDodge; }
    virtual void HandleImpact(const FHitResult& Hit,float TimeSlice=0.f,const FVector& MoveDelta=FVector::ZeroVector) override;
    virtual bool MoveUpdatedComponentImpl(const FVector& Delta,const FQuat& Rotation,bool bSweep,FHitResult* Hit=nullptr,ETeleportType Teleport=ETeleportType::None) override;
    virtual bool StepUp(const FVector& Gravity,const FVector& Delta,const FHitResult& Hit,FStepDownResult* Down=nullptr) override;
private:
    friend class FSavedMove_U01;
    void ApplyMotorLock(EU01MotorLock Reason, bool bEnabled, bool bFromCompressedFlags);
    bool bNetworkJumpHeld=false;
    uint8 LockMask = 0;
    // Never restored from a saved move or client compressed flag.
    bool bCombatAuthorityLocked = false, bCombatYawLocked = false;
    bool bEncounterControlLocked=false; // server-owned, never restored from compressed flags or saved moves
    double CombatYawDegrees = 0;
    bool bGuardAuthority=false, bFeintAuthority=false;
    double SlowAuthority=0;
    double MonsterBaseSpeedCmPerSec=300.;
    double SkillSpeedMultAuthority=1.;
    bool bReloadAuthority=false, bAimAuthority=false;
    double CastMoveSpeedMultAuthority=0.;
    bool bSprintRequested = false;
    bool bAttemptingJump = false;
    double FrameStartSeconds = 0;
    double SimulationSeconds = 0;
    float FrameDeltaSeconds = 0;
    TOptional<double> EventSeconds;
    AnimeMMORPG::U01::FJumpWindow JumpWindow;
    bool bDodgePlan=false,bPreviewDodge=false,bDodgeLostGround=false,bDodgeBlocked=false;
    double PlanBegin=0,PlanEnd=0,PlanCommitted=0;
    FVector PlanOrigin=FVector::ZeroVector,PlanDestination=FVector::ZeroVector,PlanDirection=FVector::ZeroVector;
    uint64 PlanLife=0,PlanSequence=0;
    struct FDodgeKnot {double At;FVector Position;};
    TArray<FDodgeKnot> DodgePath;
    TArray<FVector> NativeDodgePath;
    FFindFloorResult PlanFloor;
    double PlanClip=TNumericLimits<double>::Max();
    TArray<TWeakObjectPtr<AActor>> PlanBatch;
    void TrimNativeDodgePath(FVector Position);
    void WalkDodge(float Seconds,FVector Direction,double SpeedCmPerSec=1200.);
};

UCLASS()
class ANIMEMMORPG_API AU01Character : public ACharacter
{
    GENERATED_BODY()
public:
    AU01Character(const FObjectInitializer& ObjectInitializer);
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UPROPERTY(Replicated) FGuid NetworkPawnId;
    UPROPERTY(Replicated) bool bNetSprinting=false;
    UPROPERTY(ReplicatedUsing=OnRep_U07Identity) FU07RepCharacterIdentity U07Identity;
    UFUNCTION() void OnRep_U07Identity();
    void SetU07CharacterIdentity(const FU07RepCharacterIdentity& InIdentity);
    void ApplyU07AppearanceVisuals();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U02") TObjectPtr<UU02CombatComponent> Combat;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U02") TObjectPtr<UU02VitalComponent> Vital;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U08") TObjectPtr<UU08PlayerProgressComponent> Progress;
    virtual void Jump() override;
    virtual void StopJumping() override;
    virtual void CheckJumpInput(float DeltaTime) override;
    virtual bool CanJumpWhileFalling() const override;
    virtual void OnMovementModeChanged(EMovementMode PreviousMode, uint8 PreviousCustomMode = 0) override;
    bool ExecuteMotorJump(float DeltaSeconds);
    void ClearEngineJumpInput() { Super::StopJumping(); }
    UU01CharacterMovement* GetU01Movement() const;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    void SetControlLocked(bool bLocked);
    void ToggleShoulder();
    void SetDefaultShoulder(bool bRight,bool bImmediate=false);
    void UpdateWeaponBlockout(bool bRifle);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Camera")
    TObjectPtr<UCameraComponent> FollowCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Blockout")
    TObjectPtr<USceneComponent> SwordRoot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Blockout")
    TObjectPtr<UStaticMeshComponent> SwordBlade;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Blockout")
    TObjectPtr<UStaticMeshComponent> SwordGuard;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Blockout")
    TObjectPtr<UStaticMeshComponent> SwordGrip;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Blockout")
    TObjectPtr<USceneComponent> RifleRoot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Blockout")
    TObjectPtr<UStaticMeshComponent> RifleBody;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U01|Blockout")
    TObjectPtr<UStaticMeshComponent> RifleBarrel;
    // Cosmetic-only U07 temporary appearance blockout accents (NoCollision, 0 stat/hurtbox impact).
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U07|Cosmetic")
    TObjectPtr<UStaticMeshComponent> U07CosmeticHairAccent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="U07|Cosmetic")
    TObjectPtr<UStaticMeshComponent> U07CosmeticBodyAccent;

    FVector CameraPivot = FVector::ZeroVector;
    FVector DesiredCamera = FVector::ZeroVector;
    bool bCameraHit = false;
    bool bOwnerMeshHidden = false;
    float CameraDistance = 350.f;
    float ShoulderOffset = 45.f;
private:
    float ShoulderStart = 45.f;
    float ShoulderTarget = 45.f;
    float ShoulderElapsed = .15f;
    bool bCameraInitialized = false;
};
