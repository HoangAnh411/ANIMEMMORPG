#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "U01ControlPolicy.h"
#include "U01Settings.h"
#include "U03/U03TargetModel.h"
#include "U06/U06ExtendedBindings.h"
#include "U01PlayerController.generated.h"

class FJsonObject;
class UInputAction;
class UInputMappingContext;
class UU01Menu;
class IInputProcessor;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EU01ControlState : uint8 { Playing, Menu, AwaitingResume };

UCLASS()
class ANIMEMMORPG_API AU01PlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupInputComponent() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void UpdateCameraManager(float DeltaSeconds) override;
    virtual void PawnLeavingGame() override;

    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputMappingContext> MappingContext;
    // W,S,A,D order; one action per direction leaves rebind local to E.
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TArray<TObjectPtr<UInputAction>> DirectionActions;
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputAction> MouseXAction;
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputAction> MouseYAction;
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputAction> JumpAction;
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputAction> SprintAction;
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputAction> ShoulderAction;
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputAction> MenuAction;
    UPROPERTY(EditDefaultsOnly, Category="U01|Input") TObjectPtr<UInputAction> InteractAction;
    UPROPERTY(EditDefaultsOnly, Category="U01|UI") TSubclassOf<UU01Menu> MenuClass;
    UPROPERTY(BlueprintReadOnly, Category="U01") EU01ControlState ControlState = EU01ControlState::Playing;

    UFUNCTION(BlueprintCallable, Category="U01") void ResumePlaying();
    UFUNCTION(BlueprintCallable, Category="U01") void ReturnToBoot();
    UFUNCTION(BlueprintCallable, Category="U01") void QuitToDesktop();
    UFUNCTION(Exec) void U01Metrics();
    UFUNCTION(Exec) void U02FixtureCancel(const FString& Reason);
    UFUNCTION(Exec) void U02NetProbe(const FString& Kind);
    UFUNCTION(Exec) void U01NetFixture(const FString& Command);
    UFUNCTION(Server,Reliable) void ServerU01NetProbe(uint8 Kind,float Claim,FGuid Target);
    UFUNCTION(Exec) void U01FixtureReset(const FString& Station);
    UFUNCTION(Exec) void U01FixtureLock(const FString& Reason, bool bEnabled);
    UFUNCTION(BlueprintCallable, Category="U01|Lab") void ResetRunwayFixture();
    UFUNCTION(BlueprintCallable, Category="U01|Lab") void NextFixtureStation();
    UFUNCTION(BlueprintCallable, Category="U01|Lab") void ToggleInteractingFixture();
    UFUNCTION(BlueprintCallable, Category="U01|Lab") void ToggleDefeatedFixture();
    FString GetFixtureStatus() const;
    bool HasTerrainFixtures() const;
    FString GetMetricsJson() const;
    TSharedRef<FJsonObject> GetU04InputDiagnostic() const; // opt-in read-only observer, no input mutation
    bool ObservePhysicalKey(FKey Key, bool bDown, bool bChord=false);
    bool IsGameWindowActive() const;
    const AnimeMMORPG::U01::FPreferences& GetPreferences() const;
    const AnimeMMORPG::U06::FExtendedPreferences& GetExtendedPreferences() const { return ExtendedPrefs; }
    void BeginRebind(int32 Action);
    void CancelRebind();
    int32 GetPendingRebind() const {return PendingRebind;}
    FString GetSettingsStatus() const;
    bool SaveSettings(bool bExplicit=false);
    void ChangeSensitivity(float Value);
    void ChangeInvertY(bool Value);
    void ChangeRightShoulder(bool Value);
    void RestoreControlDefaults();
    void OpenControls();
    UFUNCTION(BlueprintCallable) void RequestEncounterRetry();
    UFUNCTION(BlueprintCallable) void OpenRegressionLab();
    UFUNCTION(Server,Reliable) void ServerEncounterRetry(FGuid Encounter,uint64 Revision,uint64 Sequence);
    UFUNCTION(Exec) void U03C2RetryClaim(const FString& Id,uint64 Revision,uint64 Sequence);
    UFUNCTION(Exec) void U03R1Scene();
    UFUNCTION(Exec) void U03R1Partial();
    UFUNCTION(Server,Reliable) void ServerU03R1Scene(bool Partial);
    UFUNCTION(Client,Reliable) void ClientU03R1Camera();
    void ToggleInformationTarget();
    bool InformationTarget(FVector2D& Screen,FString& Text) const;
    bool RecentHitInformation(FVector2D& Screen,FString& Text) const;
    UFUNCTION(BlueprintCallable, Category="U06") void ToggleSkillScreen();
    UFUNCTION(BlueprintCallable, Category="U06") void CloseSkillScreen();
    bool IsSkillScreenOpen() const;
    UFUNCTION(BlueprintCallable, Category="U08") void ToggleInventoryScreen();
    UFUNCTION(BlueprintCallable, Category="U08") void CloseInventoryScreen();
    bool IsInventoryScreenOpen() const;
    class UU08InventoryWidget* GetInventoryWidget() const { return InventoryWidget; }
    class UU06SkillScreenWidget* GetSkillScreenWidget() const { return SkillScreenWidget; }
    class UU08RespawnWidget* GetRespawnWidget() const { return RespawnWidget; }
    class UU09DungeonResultWidget* GetDungeonResultWidget() const { return DungeonResultWidget; }
    void DismissU09DungeonResultOverlay();
    class UU09PvPResultWidget* GetPvPResultWidget() const { return PvPResultWidget; }
    void DismissU09PvPResultOverlay();
    UFUNCTION(Server, Reliable) void ServerRequestPvPForfeit();
    UFUNCTION(Server, Reliable) void ServerRequestPvPPrepBuild(uint8 NewSpec, const TArray<uint32>& NewSlots);
    UFUNCTION(Server, Reliable) void ServerRequestReturnToHub();
    UFUNCTION(Server, Reliable) void ServerSparringAction(uint8 ActionKind, uint8 RuleSet);
private:
    friend struct FU04R1InputAccess;
    UPROPERTY(Transient) TObjectPtr<class AU03R1VisibilityWall> R1Wall;
    UPROPERTY(Transient) TObjectPtr<class ACameraActor> R1Camera;
    TWeakObjectPtr<AActor> InformationSubject;
    FGuid InformationEncounter,InformationPawn;
    uint64 InformationLife=0,InformationRevision=0,RetrySequence=0,PresentedResultRevision=0;
    AnimeMMORPG::U03::FTargetRetention TargetRetention;
    bool bInformationVisible=false;
    FVector2D InformationScreen=FVector2D::ZeroVector;
    void UpdateEncounterInformation();
    UPROPERTY(Transient) TObjectPtr<UU01Menu> MenuWidget;
    UPROPERTY(Transient) TObjectPtr<class UU06SkillScreenWidget> SkillScreenWidget;
    UPROPERTY(Transient) TObjectPtr<class UU08InventoryWidget> InventoryWidget;
    UPROPERTY(Transient) TObjectPtr<class UU08RespawnWidget> RespawnWidget;
    UPROPERTY(Transient) TObjectPtr<class UU09DungeonResultWidget> DungeonResultWidget;
    UPROPERTY(Transient) TObjectPtr<class UU09PvPResultWidget> PvPResultWidget;
    bool bDungeonResultDismissed = false;
    bool bPvPResultDismissed = false;
    void SyncU08RespawnOverlay();
    void SyncU09Overlays();
    UPROPERTY(Transient) TObjectPtr<UU01SettingsSubsystem> Settings;
    AnimeMMORPG::U06::FExtendedPreferences ExtendedPrefs;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> LocalMapping;
    TWeakObjectPtr<APawn> PresentationPawn;
    TSet<FKey> ObservedKeys;
    int32 PendingRebind=INDEX_NONE;
    TSharedPtr<IInputProcessor> PhysicalInputObserver;
    AnimeMMORPG::U01::FReleaseGate ReleaseGate;
    AnimeMMORPG::U01::FSingleKeyCapture KeyCapture;
    FDelegateHandle ActivationHandle;
    bool bWasWindowActive = true;
    bool bMotorLocked = false;
    bool bTrace = false;
    float TraceElapsed = 0;
    float ProbeSeconds = 0;
    FString RunId;
    uint64 CombatCommandSequence = 0;
    void ActivationChanged(bool bActive);
    void ReconcilePhysicalReleases();
    void QuarantineHeldKeys();
    bool RebuildLocalMapping();
    void ApplyPreferences();
    FKey ControlKey(int32 Action) const;
    bool AcceptsAction(int32 Action,bool bRequireMotor=true) const;
    bool IsMotorKey(FKey Key) const;
    void LockControls(EU01ControlState NewState, const TCHAR* Reason);
    void ApplyPlayingInputMode();
    void MoveDirection(const FInputActionValue& Value, int32 DirectionIndex);
    void MouseX(const FInputActionValue& Value);
    void MouseY(const FInputActionValue& Value);
    void JumpPressed();
    void Sprint(const FInputActionValue& Value);
    void SprintReleased();
    void ShoulderPressed();
    void MenuPressed();
    void InteractPressed();
    bool Accepts(FKey Key) const;
    bool FixtureAllowed() const;
    int32 FixtureStationIndex = 0;
    FString FixtureStation = TEXT("Runway");
};
