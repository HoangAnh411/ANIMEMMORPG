#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "U08WorldActors.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU08DropItemEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U08") FString ItemDefId;
    UPROPERTY(BlueprintReadOnly, Category="U08") int32 Quantity = 1;
};

// Replicated Checkpoint Pillar (U08.06) — player presses [G] to bind respawn anchor.
UCLASS()
class ANIMEMMORPG_API AU08CheckpointActor : public AActor
{
    GENERATED_BODY()
public:
    AU08CheckpointActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="U08|World")
    FString AnchorId = TEXT("U08_HUB_GATE");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="U08|World")
    FString DisplayName = TEXT("Cong Trung Tam An Toan");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="U08|World")
    bool bIsDefaultHub = true;

    void ConfigureCheckpoint(const FString& InAnchorId, const FString& InDisplayName, bool bInDefaultHub);
    FTransform GetRespawnTransform() const;

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PillarMesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> LabelText;
    void RefreshVisuals();
};

// Replicated City Storage / Bank Chest (U08.05) — player presses [G] to interact with Bank (160 slots).
UCLASS()
class ANIMEMMORPG_API AU08StorageActor : public AActor
{
    GENERATED_BODY()
public:
    AU08StorageActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="U08|World")
    FString DisplayName = TEXT("Ruong Kho Thanh Pho (160 o)");

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ChestMesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> LabelText;
};

// Replicated Personal Ground Loot Drop (U08.05) — spawned by Server on monster death; preserved on ERR_INVENTORY_FULL.
UCLASS()
class ANIMEMMORPG_API AU08LootDropActor : public AActor
{
    GENERATED_BODY()
public:
    AU08LootDropActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(Replicated) FString DropId;
    UPROPERTY(Replicated) FString MobSpawnId;
    UPROPERTY(Replicated) uint32 DeathGeneration = 0;
    UPROPERTY(Replicated) FString OwnerCharacterId;
    UPROPERTY(Replicated) int64 GoldAmount = 0;
    UPROPERTY(Replicated) TArray<FU08DropItemEntry> Items;
    UPROPERTY(Replicated) bool bClaimed = false;

    bool bClaimInFlight = false;
    double DespawnAtSeconds = -1.;

    void InitializeDropAuthority(
        const FString& InMobSpawnId,
        uint32 InDeathGeneration,
        const FString& InOwnerCharacterId,
        int64 InGoldAmount,
        const TArray<FU08DropItemEntry>& InItems,
        double InDespawnAtSeconds);

    FString BuildPromptText() const;
    FString BuildDeterministicIdempotencyKey(const FString& CharacterId) const;

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> DropMesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> LabelText;
    void RefreshVisuals();
};
