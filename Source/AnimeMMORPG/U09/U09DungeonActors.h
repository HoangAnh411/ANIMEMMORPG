#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "U09/U09Types.h"
#include "U09DungeonActors.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UU02HurtboxComponent;
class UU02VitalComponent;

UENUM(BlueprintType)
enum class EU09DungeonStage : uint8
{
    Staging = 0,
    Room1_Wave1 = 1,
    Room1_Wave2 = 2,
    Room2_Elite = 3,
    Room3_Boss = 4,
    Cleared = 5
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09DungeonMemberRep
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString Name;
    UPROPERTY(BlueprintReadOnly, Category="U09") uint8 Profession = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 HP = 1000;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 MaxHP = 1000;
    UPROPERTY(BlueprintReadOnly, Category="U09") bool bDead = false;
    UPROPERTY(BlueprintReadOnly, Category="U09") bool bDisconnected = false;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09DungeonClientRewardRep
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FU09DungeonResultSummary Summary;
};

// Replicated Room Gate for L_U09_DungeonSlice (closed = BlockAll + ECC_GameTraceChannel2, open = NoCollision + hidden).
// Does not modify baked RecastNavMesh so AI navigation stays valid once opened.
UCLASS()
class ANIMEMMORPG_API AU09DungeonGateActor : public AActor
{
    GENERATED_BODY()
public:
    AU09DungeonGateActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_GateState, Category="U09|Dungeon")
    FString GateId = TEXT("GATE_1");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_GateState, Category="U09|Dungeon")
    FString DisplayLabel = TEXT("Cong Phong 1");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_GateState, Category="U09|Dungeon")
    FVector GateHalfExtents = FVector(40., 400., 220.);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_GateState, Category="U09|Dungeon")
    bool bIsOpen = false;

    void ConfigureGate(const FString& InGateId, const FVector& InHalfExtents, const FString& InLabel, bool bInitiallyOpen);
    void SetGateOpenAuthority(bool bOpen);

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> GateMesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> LabelText;

    UFUNCTION() void OnRep_GateState();
    void ApplyGateState();
};

// Breakable Resonance Core spawned by Boss Mechanic 3 (8005/8006 BOSS_TargetLockBurst).
UCLASS()
class ANIMEMMORPG_API AU09DungeonCoreActor : public AActor
{
    GENERATED_BODY()
public:
    AU09DungeonCoreActor();

    virtual void PostInitializeComponents() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(VisibleAnywhere) TObjectPtr<UU02HurtboxComponent> Hurtbox;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UU02VitalComponent> Vital;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> CoreMesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> LabelText;

    UPROPERTY(Replicated) FGuid NetworkPawnId;
    UPROPERTY(Replicated) uint64 LifeGeneration = 1;
    UPROPERTY(Replicated) double DetonateAtServerSeconds = 0.0;
    UPROPERTY(Replicated) bool bDetonated = false;

    void InitializeCoreAuthority(int32 InMaxHP, double InDetonateAtServerSeconds);

private:
    void RefreshVisuals();
};

// Replicated Dungeon Instance State synchronized to all clients for HUD, Boss bar, Revive bar, and Result Widget.
UCLASS()
class ANIMEMMORPG_API AU09DungeonStateActor : public AActor
{
    GENERATED_BODY()
public:
    AU09DungeonStateActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") FString InstanceId;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") EU09DungeonMode Mode = EU09DungeonMode::Group4;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") EU09DungeonStage Stage = EU09DungeonStage::Staging;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") bool bBossEncounterActive = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") FString CurrentAnchorId = TEXT("U09_DUNGEON_START");
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") FString CurrentAnchorDisplayName = TEXT("Sanh Chuan Bi Ham Nguc");
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") FString StatusBannerText;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") int32 WipeCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") int32 RevivesCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") double StartServerSeconds = 0.0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") double WipeResetAtSeconds = 0.0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") double SoloRespawnAtSeconds = 0.0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") FString ReviveRescuerCharacterId;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") FString ReviveTargetName;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") double ReviveEndServerSeconds = 0.0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") double ReviveDurationSeconds = 5.0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") TArray<FU09DungeonMemberRep> Members;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") TArray<FU09DungeonClientRewardRep> MemberRewards;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|Dungeon") FU09DungeonResultSummary SharedResult;

    const FU09DungeonResultSummary* FindRewardForCharacter(const FString& CharacterId) const;
};
