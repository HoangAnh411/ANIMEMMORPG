#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "U06SkillTypes.h"
#include "U06SparringArena.generated.h"

class AU01Character;
class UU03TelegraphComponent;
class UTextRenderComponent;

UENUM()
enum class EU06SparringState : uint8
{
    Staging = 0,
    Active = 1,
    Finished = 2
};

USTRUCT()
struct FU06SparringSnapshot
{
    GENERATED_BODY()
    UPROPERTY() uint8 State = 0;
    UPROPERTY() uint8 RuleSet = 1; // Default PvP in Sparring arena; explicitly toggleable PvE <-> PvP in Staging.
    UPROPERTY() uint32 RoundNumber = 0;
    UPROPERTY() TObjectPtr<AU01Character> FighterA;
    UPROPERTY() TObjectPtr<AU01Character> FighterB;
    UPROPERTY() FGuid WinnerPawnId;
    UPROPERTY() FString WinnerLabel;
    UPROPERTY() FString StatusNotice;
};

// Replicated Safe Zone volume with depth-tested ground perimeter (no collision, no debug-draw dependency).
UCLASS()
class ANIMEMMORPG_API AU06SafeZoneVolume : public AActor
{
    GENERATED_BODY()
public:
    AU06SafeZoneVolume();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void ConfigureZone(const FVector& InHalfExtents, const FString& InLabel);
    bool ContainsLocation(const FVector& WorldPos) const;
    bool IsZoneActive() const { return bZoneActive; }
    void SetZoneActive(bool bInActive);

private:
    UPROPERTY(Replicated) FVector HalfExtents = FVector(450., 450., 220.);
    UPROPERTY(Replicated) FString LabelText = TEXT("[ KHU AN TOAN - SAFE ZONE | K ]");
    UPROPERTY(Replicated) bool bZoneActive = true;
    UPROPERTY(Transient) TObjectPtr<UU03TelegraphComponent> PerimeterTelegraph;
    UPROPERTY(Transient) TObjectPtr<UTextRenderComponent> LabelComponent;
    void UpdateVisuals();
};

// Server-authoritative 1v1 Sparring Arena on L_NetworkLab (?U06Sparring=1), completely isolated from U03/U05 PvE stations.
UCLASS()
class ANIMEMMORPG_API AU06SparringArena : public AActor
{
    GENERATED_BODY()
public:
    AU06SparringArena();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    static AU06SparringArena* GetActive(const UWorld* World);
    static AU06SparringArena* ForSubject(const AActor* Subject);
    static bool CanDamage(const AActor* Source, const AActor* Target);

    const FU06SparringSnapshot& GetSnapshot() const { return Snapshot; }

    void InitializeArena(const FVector& InCenter, AnimeMMORPG::U06::ERuleSet InitialRuleSet);
    void RegisterFighter(AU01Character* Pawn);
    void UnregisterFighter(AController* Exiting);
    bool SetRuleSet(AnimeMMORPG::U06::ERuleSet NewRuleSet);
    bool StartRound(double At);
    bool ReturnToStaging(double At);
    void ConfirmDefeat(AActor* Defeated, double At);

private:
    UPROPERTY(Replicated) FU06SparringSnapshot Snapshot;
    UPROPERTY(Replicated) FVector ArenaCenter = FVector(14000., -1200., 98.15);
    UPROPERTY(Transient) TObjectPtr<AU06SafeZoneVolume> StagingSafeZone;

    FTransform SpawnTransformA() const;
    FTransform SpawnTransformB() const;
    void SyncFighterAuthorities(bool bInMatch, bool bInSafeZone);
    void LogSparringEvent(const TCHAR* Event, double At) const;
};
