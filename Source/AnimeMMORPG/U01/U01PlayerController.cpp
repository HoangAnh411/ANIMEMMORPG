#include "U01PlayerController.h"
#include "U04/U04BFPSFixture.h"
#include "U03/U03Encounter.h"
#include "Camera/CameraActor.h"
#include "U01Character.h"
#include "U01PhysicalInput.h"
#include "U01DodgeInput.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06SkillScreenWidget.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08InventoryWidget.h"
#include "U08/U08RespawnWidget.h"
#include "U09/U09DungeonActors.h"
#include "U09/U09DungeonWidgets.h"
#include "U09/U09PvPActors.h"
#include "U09/U09PvPMatchSubsystem.h"
#include "U09/U09PvPWidgets.h"
#include "U06/U06SparringArena.h"
#include "EngineUtils.h"
#include "U01AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "U01Menu.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "UObject/UObjectIterator.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Console.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Widgets/SViewport.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogU01Control, Log, All);

namespace
{
bool PhysicalDown(FKey Key)
{
#if PLATFORM_WINDOWS
    const uint32 Code=AnimeMMORPG::U01::WindowsVirtualKey(Key);
    return Code && (::GetAsyncKeyState(Code)&0x8000)!=0;
#else
    return false;
#endif
}
const TCHAR* FixtureStations[] = { TEXT("Runway"), TEXT("Slope30"), TEXT("Slope44"), TEXT("Slope45"), TEXT("Slope46"), TEXT("Slope60"),
    TEXT("Step20"), TEXT("Step40"), TEXT("Step60"), TEXT("Ceiling180"), TEXT("Ceiling260"), TEXT("Ledge"), TEXT("Corridor120") };
class FU01PhysicalObserver final : public IInputProcessor
{
public:
    explicit FU01PhysicalObserver(AU01PlayerController* InPC) : PC(InPC) {}
    virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        if (PC.IsValid() && !Event.IsRepeat())return PC->ObservePhysicalKey(Event.GetKey(),true,
            (Event.IsShiftDown()&&Event.GetKey()!=EKeys::LeftShift&&Event.GetKey()!=EKeys::RightShift)||Event.IsAltDown()||Event.IsCommandDown()||(Event.IsControlDown()&&Event.GetKey()!=EKeys::LeftControl&&Event.GetKey()!=EKeys::RightControl));
        return false;
    }
    virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        if (PC.IsValid())return PC->ObservePhysicalKey(Event.GetKey(),false);
        return false;
    }
    virtual bool HandleMouseButtonDownEvent(FSlateApplication&,const FPointerEvent& Event) override
    {return PC.IsValid()&&PC->ObservePhysicalKey(Event.GetEffectingButton(),true,Event.IsShiftDown()||Event.IsControlDown()||Event.IsAltDown()||Event.IsCommandDown());}
    virtual bool HandleMouseButtonUpEvent(FSlateApplication&,const FPointerEvent& Event) override
    {return PC.IsValid()&&PC->ObservePhysicalKey(Event.GetEffectingButton(),false);}
    virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication&,const FPointerEvent&,const FPointerEvent*) override
    {return PC.IsValid()&&PC->GetPendingRebind()!=INDEX_NONE&&PC->ObservePhysicalKey(EKeys::MouseScrollUp,true);}
private:
    TWeakObjectPtr<AU01PlayerController> PC;
};
}

void AU01PlayerController::BeginPlay()
{
    Super::BeginPlay();
    // Remote server controllers must not create a widget, touch Slate, capture a mouse or install a mapping.
    if (!IsLocalPlayerController() || GetNetMode() == NM_DedicatedServer) return;
    RunId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    bTrace = FParse::Param(FCommandLine::Get(), TEXT("U01Trace"));
    FParse::Value(FCommandLine::Get(), TEXT("U01ProbeSeconds="), ProbeSeconds);
    Settings=ULocalPlayer::GetSubsystem<UU01SettingsSubsystem>(GetLocalPlayer());
    if(Settings)Settings->EnsureLoaded();
    RebuildLocalMapping();ApplyPreferences();
    if (MenuClass) MenuWidget = CreateWidget<UU01Menu>(this, MenuClass);
    SkillScreenWidget = CreateWidget<UU06SkillScreenWidget>(this, UU06SkillScreenWidget::StaticClass());
    if (HasAuthority() && GetWorld() && GetWorld()->GetMapName().EndsWith(TEXT("L_CharacterCombatLab")))
    {
        bool bHasZone = false;
        for (TActorIterator<AU06SafeZoneVolume> It(GetWorld()); It; ++It) { bHasZone = true; break; }
        if (!bHasZone)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            // Safe Zone #1: Runway / Regression lab origin (0, 0, 98.15).
            if (auto* Z0 = GetWorld()->SpawnActor<AU06SafeZoneVolume>(AU06SafeZoneVolume::StaticClass(), FTransform(FVector(0., 0., 98.15)), Params))
                Z0->ConfigureZone(FVector(350., 350., 220.), TEXT("[ KHU AN TOAN - SAFE ZONE | NHAN K ]"));
            // Safe Zone #2: Station A staging corner (-12 m behind spawn, 17 m from monster > 15 m leash).
            if (auto* Z1 = GetWorld()->SpawnActor<AU06SafeZoneVolume>(AU06SafeZoneVolume::StaticClass(), FTransform(FVector(13800., 0., 98.15)), Params))
                Z1->ConfigureZone(FVector(350., 350., 220.), TEXT("[ KHU AN TOAN - SAFE ZONE | NHAN K ]"));
        }
    }
    if (FSlateApplication::IsInitialized())
    {
        PhysicalInputObserver = MakeShared<FU01PhysicalObserver>(this);
        FSlateApplication::Get().RegisterInputPreProcessor(PhysicalInputObserver, 0);
        ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &AU01PlayerController::ActivationChanged);
    }
    PlayerCameraManager->ViewPitchMin = -70;
    PlayerCameraManager->ViewPitchMax = 60;
    bWasWindowActive = IsGameWindowActive();
    ApplyPlayingInputMode();
    if (!bWasWindowActive) LockControls(EU01ControlState::AwaitingResume, TEXT("InitialWindowInactive"));
    UE_LOG(LogU01Control, Display, TEXT("Begin local PID=%u world=%s net=%d pawn=%s"),
        FPlatformProcess::GetCurrentProcessId(), *GetWorld()->GetPathName(), int32(GetNetMode()), *GetNameSafe(GetPawn()));
}

void AU01PlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsLocalPlayerController())
    {
        if (MenuWidget) { MenuWidget->RemoveFromParent(); MenuWidget = nullptr; }
        if (SkillScreenWidget) { SkillScreenWidget->RemoveFromParent(); SkillScreenWidget = nullptr; }
        if (FSlateApplication::IsInitialized())
        {
            FSlateApplication::Get().UnregisterInputPreProcessor(PhysicalInputObserver);
            FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
        }
        PhysicalInputObserver.Reset();
        if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
            if (LocalMapping) Subsystem->RemoveMappingContext(LocalMapping);
        LocalMapping=nullptr;PendingRebind=INDEX_NONE;ObservedKeys.Empty();
    }
    Super::EndPlay(Reason);
}

void AU01PlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (auto* Input = Cast<UEnhancedInputComponent>(InputComponent))
    {
        for (int32 Index = 0; Index < FMath::Min(4, DirectionActions.Num()); ++Index)
            if (DirectionActions[Index]) Input->BindAction(DirectionActions[Index], ETriggerEvent::Triggered, this, &AU01PlayerController::MoveDirection, Index);
        if (MouseXAction) Input->BindAction(MouseXAction, ETriggerEvent::Triggered, this, &AU01PlayerController::MouseX);
        if (MouseYAction) Input->BindAction(MouseYAction, ETriggerEvent::Triggered, this, &AU01PlayerController::MouseY);
        if (JumpAction) Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AU01PlayerController::JumpPressed);
        if (SprintAction)
        {
            Input->BindAction(SprintAction, ETriggerEvent::Triggered, this, &AU01PlayerController::Sprint);
            Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AU01PlayerController::SprintReleased);
            Input->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AU01PlayerController::SprintReleased);
        }
        if (ShoulderAction) Input->BindAction(ShoulderAction, ETriggerEvent::Started, this, &AU01PlayerController::ShoulderPressed);
        if (MenuAction) Input->BindAction(MenuAction, ETriggerEvent::Started, this, &AU01PlayerController::MenuPressed);
        if (InteractAction) Input->BindAction(InteractAction,ETriggerEvent::Started,this,&AU01PlayerController::InteractPressed);
    }
}

bool AU01PlayerController::IsGameWindowActive() const
{
    if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().IsActive()) return false;
    const ULocalPlayer* LP = GetLocalPlayer();
    if (!LP || !LP->ViewportClient) return false;
    const TSharedPtr<SViewport> ViewportWidget = LP->ViewportClient->GetGameViewportWidget();
    if (!ViewportWidget.IsValid()) return false;
    const auto Window = FSlateApplication::Get().FindWidgetWindow(ViewportWidget.ToSharedRef());
    return Window.IsValid() && Window->IsActive();
}

void AU01PlayerController::ActivationChanged(bool bActive)
{
    if (!bActive) LockControls(EU01ControlState::AwaitingResume, TEXT("ApplicationDeactivated"));
    // Activation alone never calls ResumePlaying.
}

void AU01PlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if (!IsLocalPlayerController() || GetNetMode() == NM_DedicatedServer) return;
    const bool bActive = IsGameWindowActive();
    if (bWasWindowActive && !bActive) LockControls(EU01ControlState::AwaitingResume, TEXT("WindowDeactivated"));
    bWasWindowActive = bActive;
    if (bActive) ReconcilePhysicalReleases();
    if (auto* ControlledCharacter = Cast<AU01Character>(GetPawn())) ControlledCharacter->SetControlLocked(bMotorLocked);
    if(PresentationPawn.Get()!=GetPawn()){ApplyPreferences();PresentationPawn=GetPawn();}
    SyncU08RespawnOverlay();
    SyncU09Overlays();
}

void AU01PlayerController::UpdateCameraManager(float DeltaSeconds)
{
    if(R1Camera&&GetPawn()&&FParse::Param(FCommandLine::Get(),TEXT("U03R1VisibilityProbe")))
    {R1Camera->SetActorLocation(GetPawn()->GetActorLocation()+FVector(-600,0,120));R1Camera->SetActorRotation(FRotator(-9,0,0));}
    Super::UpdateCameraManager(DeltaSeconds);
    if (!IsLocalPlayerController() || GetNetMode() == NM_DedicatedServer) return;
    UpdateEncounterInformation();
    // Sample after PCM has resolved this frame's view, never its previous-frame cache.
    TraceElapsed += DeltaSeconds;
    if (bTrace && TraceElapsed >= (FParse::Param(FCommandLine::Get(),TEXT("U02Trace")) ? 1.f/60 : .2f))
    {
        UE_LOG(LogU01Control, Display, TEXT("Metrics %s"), *GetMetricsJson());
        TraceElapsed = 0;
    }
#if !UE_BUILD_SHIPPING
    // Headless/load smoke fixture only; never counted as real mouse/focus input.
    if (ProbeSeconds > 0 && GetWorld()->GetTimeSeconds() >= ProbeSeconds)
    {
        U01Metrics();
        ProbeSeconds = 0;
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
    }
#endif
}

void AU01PlayerController::ReconcilePhysicalReleases()
{
#if PLATFORM_WINDOWS
    // Enhanced Input/Slate may flush or miss KeyUp while inactive. Read the actual OS
    // high bit, never the flushed PlayerInput state. Returning focus alone is not a release.
    TSet<FKey> Keys=ObservedKeys;
    for(FKey Binding:GetPreferences().Keys)for(FKey Key:AnimeMMORPG::U01::PhysicalKeys(Binding))Keys.Add(Key);
    for(FKey Binding:ExtendedPrefs.Keys)for(FKey Key:AnimeMMORPG::U01::PhysicalKeys(Binding))Keys.Add(Key);
    Keys.Add(EKeys::Escape);
    Keys.Add(EKeys::LeftMouseButton);
    for (FKey Key:Keys)
        if (!PhysicalDown(Key))
        {
            if(ObservedKeys.Contains(Key)&&AnimeMMORPG::U01::CanonicalKey(Key)==ControlKey(AnimeMMORPG::U01::Guard))
                if(auto* C=Cast<AU01Character>(GetPawn());C&&C->Combat)
                {
                    if(C->Combat->GetU06Loadout().bHasAimMode)
                        C->Combat->SubmitAimIntent(false,++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw);
                    else
                        C->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::GuardRelease,++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw);
                }
            ReleaseGate.Up(Key);ObservedKeys.Remove(Key);
        }
    bool JumpHeld=false;for(FKey Key:AnimeMMORPG::U01::PhysicalKeys(ControlKey(AnimeMMORPG::U01::Jump)))JumpHeld|=PhysicalDown(Key);
    if(!JumpHeld)if(auto* InputPawn=Cast<AU01Character>(GetPawn()))InputPawn->StopJumping();
#endif
}

bool AU01PlayerController::ObservePhysicalKey(FKey Key, bool bDown,bool bChord)
{
    if (!IsGameWindowActive()) return false; // Another window's releases never re-arm gameplay.
    const bool bNewPhysicalEdge = AnimeMMORPG::U01::IsNewObservedPress(ObservedKeys,Key,bDown);
    const auto* LP=GetLocalPlayer();
    const bool bConsoleInput=LP&&LP->ViewportClient&&LP->ViewportClient->ViewportConsole&&LP->ViewportClient->ViewportConsole->ConsoleActive();
    if(PendingRebind!=INDEX_NONE)
    {
        if(bDown){ObservedKeys.Add(Key);ReleaseGate.Down(Key,true);}
        else{ObservedKeys.Remove(Key);ReleaseGate.Up(Key);}
        const auto Decision=KeyCapture.Observe(Key,bDown,bChord);
        if(Decision==AnimeMMORPG::U01::ECaptureDecision::Cancel){CancelRebind();return true;}
        if(Decision==AnimeMMORPG::U01::ECaptureDecision::Wait)
        {
            if(bDown&&Settings)Settings->SetNotice(TEXT("Nhả Ctrl để gán phím đơn; không nhận tổ hợp Ctrl + phím khác."));
            return true;
        }
        if(Settings&&Settings->Bind(PendingRebind,Key,Decision==AnimeMMORPG::U01::ECaptureDecision::RejectChord))
        {
            UE_LOG(LogU01Control,Display,TEXT("Rebind action=%d key=%s localPlayer=%s"),PendingRebind,*Key.ToString(),*GetPathNameSafe(GetLocalPlayer()));
            PendingRebind=INDEX_NONE;KeyCapture.Reset();QuarantineHeldKeys();FlushPressedKeys();RebuildLocalMapping();
        }
        else UE_LOG(LogU01Control,Display,TEXT("RebindRejected key=%s reason=%s"),*Key.ToString(),*GetSettingsStatus());
        return true;
    }
    if (bDown)
    {
        ObservedKeys.Add(Key);
        const auto* MotorPawn = Cast<AU01Character>(GetPawn());
        const bool bFixtureBlocked = MotorPawn &&
            (MotorPawn->GetU01Movement()->GetLockMask() & (uint8(EU01MotorLock::Control)|uint8(EU01MotorLock::Interacting)|uint8(EU01MotorLock::Defeated))) && IsMotorKey(Key);
        ReleaseGate.Down(Key, ControlState != EU01ControlState::Playing || bFixtureBlocked || bConsoleInput);
        if(U04B::InputDiagnosticEnabled(GetWorld())){auto J=GetU04InputDiagnostic();J->SetStringField(TEXT("key"),Key.ToString());J->SetBoolField(TEXT("down"),true);J->SetBoolField(TEXT("newEdge"),bNewPhysicalEdge);J->SetBoolField(TEXT("console"),bConsoleInput);U04B::Event(GetWorld(),TEXT("PhysicalEdge"),J);}
        UE_LOG(LogU01Control, Display, TEXT("PhysicalPress key=%s state=%d accepted=%d reason=%s"),
            *Key.ToString(), int32(ControlState), IsMotorKey(Key) ? Accepts(Key) : (ControlState == EU01ControlState::Playing && ReleaseGate.Allows(Key)),
            ControlState != EU01ControlState::Playing ? TEXT("ControlLocked") : bFixtureBlocked ? TEXT("MotorFixtureLocked") : (ReleaseGate.Allows(Key) ? TEXT("Ready") : TEXT("AwaitingPhysicalRelease")));
        if (bNewPhysicalEdge && !bConsoleInput && ExtendedPrefs.Keys.IsValidIndex(AnimeMMORPG::U06::SkillScreen)
            && AnimeMMORPG::U01::CanonicalKey(Key) == AnimeMMORPG::U01::CanonicalKey(ExtendedPrefs.Keys[AnimeMMORPG::U06::SkillScreen]))
        {
            if (IsSkillScreenOpen()) { CloseSkillScreen(); return true; }
            if (ControlState == EU01ControlState::Playing && !bMotorLocked && ReleaseGate.Allows(Key)) { ToggleSkillScreen(); return true; }
        }
        if (bNewPhysicalEdge && !bConsoleInput && AnimeMMORPG::U01::CanonicalKey(Key) == EKeys::I)
        {
            if (IsInventoryScreenOpen()) { CloseInventoryScreen(); return true; }
            if (ControlState == EU01ControlState::Playing && !bMotorLocked && ReleaseGate.Allows(Key)) { ToggleInventoryScreen(); return true; }
        }
        // The preprocessor sees UMG clicks BEFORE Resume changes state. No UI click can become an attack.
        if(bNewPhysicalEdge && !bConsoleInput && ControlState==EU01ControlState::Playing && !bMotorLocked && ReleaseGate.Allows(Key))
            if(auto* C=Cast<AU01Character>(GetPawn());C&&C->Combat)
            {
                using namespace AnimeMMORPG::U01;
                const AnimeMMORPG::U03::ECommand Commands[]={AnimeMMORPG::U03::ECommand::Attack,AnimeMMORPG::U03::ECommand::Guard,AnimeMMORPG::U03::ECommand::Dodge,AnimeMMORPG::U03::ECommand::Escape,AnimeMMORPG::U03::ECommand::Q,AnimeMMORPG::U03::ECommand::E,AnimeMMORPG::U03::ECommand::Target};
                for(int32 I=Attack;I<=Target;++I)if(CanonicalKey(Key)==ControlKey(I))
                {
                    if(I==Target){ToggleInformationTarget();continue;}
                    const FVector2D DodgeDirection=I==Dodge?ObservedDodgeDirection(ObservedKeys,ReleaseGate,GetPreferences()):FVector2D::ZeroVector;
                    const float ForwardInput=I==Dodge?DodgeDirection.X:float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Forward))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Forward)))-float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Backward))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Backward)));
                    const float RightInput=I==Dodge?DodgeDirection.Y:float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Right))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Right)))-float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Left))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Left)));
                    if(U04B::InputDiagnosticEnabled(GetWorld())){auto J=GetU04InputDiagnostic();J->SetNumberField(TEXT("command"),double(CombatCommandSequence+1));J->SetNumberField(TEXT("commandType"),uint8(Commands[I-Attack]));J->SetNumberField(TEXT("sentX"),ForwardInput);J->SetNumberField(TEXT("sentY"),RightInput);U04B::Event(GetWorld(),TEXT("IntentDirection"),J);}
                    if(I==Attack && C->Combat->GetU06Loadout().bUsesAmmo)
                    {
                        C->Combat->SubmitAttackWithPitchIntent(++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw,GetControlRotation().Pitch,FVector2D(ForwardInput,RightInput));
                        continue;
                    }
                    if(I==Guard && C->Combat->GetU06Loadout().bHasAimMode)
                    {
                        C->Combat->SubmitAimIntent(true,++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw);
                        continue;
                    }
                    if(I==SkillQ||I==SkillE)
                    {
                        const uint8 SlotIndex=I==SkillQ?0:1;
                        const auto& Loadout=C->Combat->GetU06Loadout();
                        const uint32 ExpectedLegacy=I==SkillQ?AnimeMMORPG::U06::KiemVuCode::HuTram:AnimeMMORPG::U06::KiemVuCode::PhaThe;
                        const bool bUseLegacy=Loadout.Profession==uint8(AnimeMMORPG::U06::EProfession::KiemVu)
                            &&(!Loadout.SlotCodes.IsValidIndex(SlotIndex)||Loadout.SlotCodes[SlotIndex]==ExpectedLegacy);
                        if(!bUseLegacy)
                        {
                            C->Combat->SubmitSkillSlotIntent(SlotIndex,++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw,GetControlRotation().Pitch,FVector2D(ForwardInput,RightInput));
                            continue;
                        }
                    }
                    C->Combat->SubmitCombatIntent(Commands[I-Attack],++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw,FVector2D(ForwardInput,RightInput));
                }
                for(int32 ExtIdx=AnimeMMORPG::U06::SkillR;ExtIdx<=AnimeMMORPG::U06::Skill4;++ExtIdx)
                {
                    if(ExtendedPrefs.Keys.IsValidIndex(ExtIdx)&&CanonicalKey(Key)==CanonicalKey(ExtendedPrefs.Keys[ExtIdx]))
                    {
                        const float ForwardInput=float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Forward))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Forward)))-float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Backward))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Backward)));
                        const float RightInput=float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Right))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Right)))-float(IsInputKeyDown(ControlKey(AnimeMMORPG::U01::Left))&&ReleaseGate.Allows(ControlKey(AnimeMMORPG::U01::Left)));
                        C->Combat->SubmitSkillSlotIntent(uint8(2+ExtIdx),++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw,GetControlRotation().Pitch,FVector2D(ForwardInput,RightInput));
                    }
                }
                if(ExtendedPrefs.Keys.IsValidIndex(AnimeMMORPG::U06::Reload)&&CanonicalKey(Key)==CanonicalKey(ExtendedPrefs.Keys[AnimeMMORPG::U06::Reload]))
                    C->Combat->SubmitReloadIntent(++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw);
            }
    }
    else
    {
        if(AnimeMMORPG::U01::CanonicalKey(Key)==ControlKey(AnimeMMORPG::U01::Guard))
            if(auto* C=Cast<AU01Character>(GetPawn());C&&C->Combat)
            {
                if(C->Combat->GetU06Loadout().bHasAimMode)
                    C->Combat->SubmitAimIntent(false,++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw);
                else
                    C->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::GuardRelease,++CombatCommandSequence,GetWorld()->GetTimeSeconds(),GetControlRotation().Yaw);
            }
        ReleaseGate.Up(Key);ObservedKeys.Remove(Key);
        if(U04B::InputDiagnosticEnabled(GetWorld())){auto J=GetU04InputDiagnostic();J->SetStringField(TEXT("key"),Key.ToString());J->SetBoolField(TEXT("down"),false);J->SetBoolField(TEXT("console"),bConsoleInput);U04B::Event(GetWorld(),TEXT("PhysicalEdge"),J);}
        if (AnimeMMORPG::U01::CanonicalKey(Key)==ControlKey(AnimeMMORPG::U01::Jump)) if (auto* ControlledCharacter = Cast<AU01Character>(GetPawn())) ControlledCharacter->StopJumping();
        UE_LOG(LogU01Control, Display, TEXT("PhysicalRelease/Rearm key=%s"), *Key.ToString());
    }
    return false;
}

bool AU01PlayerController::Accepts(FKey Key) const
{
    const auto* MotorPawn = Cast<AU01Character>(GetPawn());
    return ControlState == EU01ControlState::Playing && !bMotorLocked && ReleaseGate.Allows(Key) && IsGameWindowActive()
        && MotorPawn && !MotorPawn->GetU01Movement()->IsMotorLocked();
}

const AnimeMMORPG::U01::FPreferences& AU01PlayerController::GetPreferences() const
{
    static const AnimeMMORPG::U01::FPreferences Defaults;
    return Settings?Settings->Get():Defaults;
}
FKey AU01PlayerController::ControlKey(int32 Action) const
{
    return GetPreferences().Keys.IsValidIndex(Action)?GetPreferences().Keys[Action]:FKey();
}
bool AU01PlayerController::IsMotorKey(FKey Key) const
{
    for(int32 I=0;I<=AnimeMMORPG::U01::Sprint;++I)
        if(AnimeMMORPG::U01::CanonicalKey(Key)==ControlKey(I))return true;
    return false;
}
bool AU01PlayerController::AcceptsAction(int32 Action,bool bRequireMotor) const
{
    if(ControlState!=EU01ControlState::Playing||bMotorLocked||!IsGameWindowActive())return false;
    const auto* InputCharacter=Cast<AU01Character>(GetPawn());
    if(!InputCharacter||(bRequireMotor&&InputCharacter->GetU01Movement()->IsMotorLocked()))return false;
    for(FKey Key:AnimeMMORPG::U01::PhysicalKeys(ControlKey(Action)))
        if(IsInputKeyDown(Key)&&ReleaseGate.Allows(Key))return true;
    return false;
}
void AU01PlayerController::QuarantineHeldKeys()
{
    if(PhysicalDown(EKeys::LeftMouseButton))ReleaseGate.Down(EKeys::LeftMouseButton,true);
    for(FKey Binding:GetPreferences().Keys)for(FKey Key:AnimeMMORPG::U01::PhysicalKeys(Binding))
        if(PhysicalDown(Key))ReleaseGate.Down(Key,true);
    for(FKey Binding:ExtendedPrefs.Keys)for(FKey Key:AnimeMMORPG::U01::PhysicalKeys(Binding))
        if(PhysicalDown(Key))ReleaseGate.Down(Key,true);
    ReleaseGate.Lock();
}
bool AU01PlayerController::RebuildLocalMapping()
{
    if(!GetLocalPlayer())return false;
    TArray<const UInputAction*> Actions;
    for(int32 I=0;I<4;++I)Actions.Add(DirectionActions.IsValidIndex(I)?DirectionActions[I].Get():nullptr);
    Actions.Append({JumpAction.Get(),SprintAction.Get(),ShoulderAction.Get(),InteractAction.Get()});
    auto* NewMapping=AnimeMMORPG::U01::MakeLocalMapping(GetLocalPlayer(),MappingContext,GetPreferences(),Actions);
    auto* Input=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if(!NewMapping||!Input)
    {
        if(Settings)Settings->SetNotice(TEXT("Input configuration missing: cannot apply controls."));
        UE_LOG(LogU01Control,Error,TEXT("Local mapping configuration incomplete"));return false;
    }
    if(LocalMapping)Input->RemoveMappingContext(LocalMapping);
    LocalMapping=NewMapping;
    FModifyContextOptions Options;Options.bIgnoreAllPressedKeysUntilRelease=true;
    Input->AddMappingContext(LocalMapping,0,Options);
    return true;
}
void AU01PlayerController::ApplyPreferences()
{
    if(auto* InputCharacter=Cast<AU01Character>(GetPawn()))
        InputCharacter->SetDefaultShoulder(GetPreferences().bRightShoulder,PresentationPawn.Get()!=GetPawn());
}
void AU01PlayerController::BeginRebind(int32 Action)
{
    if(!Settings||ControlState==EU01ControlState::Playing||Action<0||Action>=AnimeMMORPG::U01::ControlCount)return;
    KeyCapture.Reset();PendingRebind=Action;Settings->SetNotice(TEXT("Nhấn một phím/nút chuột. Escape hủy. Không nhận tổ hợp."));
}
void AU01PlayerController::CancelRebind()
{
    if(PendingRebind!=INDEX_NONE&&Settings)Settings->SetNotice(TEXT("Đã hủy đổi phím."));
    PendingRebind=INDEX_NONE;KeyCapture.Reset();
}
FString AU01PlayerController::GetSettingsStatus() const {return Settings?Settings->GetStatus():TEXT("Settings unavailable");}
bool AU01PlayerController::SaveSettings(bool bExplicit)
{
    const bool Result=!Settings||Settings->Save(bExplicit);
    if(!Result)UE_LOG(LogU01Control,Warning,TEXT("SettingsSaveFailed %s"),*GetSettingsStatus());
    return Result;
}
void AU01PlayerController::ChangeSensitivity(float Value){if(Settings)Settings->SetSensitivity(Value);}
void AU01PlayerController::ChangeInvertY(bool Value){if(Settings)Settings->SetInvertY(Value);}
void AU01PlayerController::ChangeRightShoulder(bool Value){if(Settings){Settings->SetRightShoulder(Value);ApplyPreferences();}}
void AU01PlayerController::RestoreControlDefaults()
{
    if(!Settings)return;
    QuarantineHeldKeys();CancelRebind();FlushPressedKeys();Settings->RestoreDefaults();RebuildLocalMapping();ApplyPreferences();
}
void AU01PlayerController::OpenControls(){if(MenuWidget)MenuWidget->ShowControls();}

void AU01PlayerController::MoveDirection(const FInputActionValue& Value, int32 DirectionIndex)
{
    if (DirectionIndex < 0 || DirectionIndex > 3 || !Value.Get<bool>() || !AcceptsAction(DirectionIndex)) return;
    if (auto* ControlledCharacter = Cast<AU01Character>(GetPawn()))
    {
        const FRotationMatrix Yaw(FRotator(0, GetControlRotation().Yaw, 0));
        const FVector Direction = Yaw.GetUnitAxis(DirectionIndex < 2 ? EAxis::X : EAxis::Y);
        ControlledCharacter->AddMovementInput(Direction, (DirectionIndex == 1 || DirectionIndex == 2) ? -1 : 1);
    }
}

void AU01PlayerController::MouseX(const FInputActionValue& Value)
{
    if (ControlState == EU01ControlState::Playing && IsGameWindowActive())
        SetControlRotation(AnimeMMORPG::U01::ApplyMouse(GetControlRotation(), Value.Get<float>(), 0, GetPreferences().Sensitivity));
}
void AU01PlayerController::MouseY(const FInputActionValue& Value)
{
    if (ControlState == EU01ControlState::Playing && IsGameWindowActive())
        SetControlRotation(AnimeMMORPG::U01::ApplyMouse(GetControlRotation(), 0, Value.Get<float>()*(GetPreferences().bInvertY?-1:1), GetPreferences().Sensitivity));
}
void AU01PlayerController::JumpPressed()
{
    if (AcceptsAction(AnimeMMORPG::U01::Jump)) if (auto* ControlledCharacter = Cast<AU01Character>(GetPawn())) ControlledCharacter->Jump();
}
void AU01PlayerController::Sprint(const FInputActionValue& Value)
{
    if (auto* MotorPawn = Cast<AU01Character>(GetPawn()))
        MotorPawn->GetU01Movement()->SetSprintRequested(Value.Get<bool>() &&
            AcceptsAction(AnimeMMORPG::U01::Sprint));
}
void AU01PlayerController::SprintReleased()
{
    if (auto* MotorPawn = Cast<AU01Character>(GetPawn())) MotorPawn->GetU01Movement()->SetSprintRequested(false);
}
void AU01PlayerController::ShoulderPressed()
{
    if (AcceptsAction(AnimeMMORPG::U01::Shoulder,false))
        if (auto* ControlledCharacter = Cast<AU01Character>(GetPawn())) ControlledCharacter->ToggleShoulder();
}
void AU01PlayerController::MenuPressed() { LockControls(EU01ControlState::Menu, TEXT("Escape")); }
void AU01PlayerController::InteractPressed()
{
    if (!AcceptsAction(AnimeMMORPG::U01::Interact, false)) return;
    if (FixtureAllowed())
    {
        ToggleInteractingFixture();
        return;
    }
    if (auto* C = Cast<AU01Character>(GetPawn()); C && C->Progress)
    {
        C->Progress->RequestInteract();
    }
}

void AU01PlayerController::LockControls(EU01ControlState NewState, const TCHAR* Reason)
{
    if (!IsLocalPlayerController()) return;
    QuarantineHeldKeys();CancelRebind();
    ControlState = NewState;
    bMotorLocked = true;
    if (auto* ControlledCharacter = Cast<AU01Character>(GetPawn())) ControlledCharacter->SetControlLocked(true);
    if (auto* C=Cast<AU01Character>(GetPawn()); C && C->Combat) C->Combat->SetControlPlaying(false);
    FlushPressedKeys();
    bShowMouseCursor = true;
    if (SkillScreenWidget && SkillScreenWidget->IsInViewport()) SkillScreenWidget->RemoveFromParent();
    if (InventoryWidget && InventoryWidget->IsInViewport()) InventoryWidget->RemoveFromParent();
    if (MenuWidget)
    {
        MenuWidget->ShowMainMenu();
        if (!MenuWidget->IsInViewport()) MenuWidget->AddToPlayerScreen(100);
        SetInputMode(FInputModeUIOnly().SetWidgetToFocus(MenuWidget->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    }
    if (auto* LP = GetLocalPlayer()) if (UGameViewportClient* Viewport = LP->ViewportClient.Get())
    {
        Viewport->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
        Viewport->SetMouseLockMode(EMouseLockMode::DoNotLock);
    }
    UE_LOG(LogU01Control, Display, TEXT("ControlLock state=%d reason=%s PID=%u pawn=%s world=%s"),
        int32(ControlState), Reason, FPlatformProcess::GetCurrentProcessId(), *GetNameSafe(GetPawn()), *GetWorld()->GetPathName());
}

void AU01PlayerController::ApplyPlayingInputMode()
{
    bShowMouseCursor = false;
    SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
    if (auto* LP = GetLocalPlayer()) if (UGameViewportClient* Viewport = LP->ViewportClient.Get())
    {
        Viewport->SetMouseCaptureMode(EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
        Viewport->SetMouseLockMode(EMouseLockMode::LockOnCapture);
        Viewport->SetHideCursorDuringCapture(true);
    }
}

void AU01PlayerController::ResumePlaying()
{
    if (!IsLocalPlayerController() || !IsGameWindowActive()) return;
    if(auto* E=AU03Encounter::ForSubject(GetPawn()))
    {
        const auto* P=Cast<AU01Character>(GetPawn());
        if(E->GetSnapshot().Result!=0||!P||P->Combat->GetCombatSnapshot().EncounterRevision!=E->GetSnapshot().Revision||P->Vital->GetSnapshot().Generation!=P->Combat->GetCombatSnapshot().LifeGeneration)return;
    }
    if(!SaveSettings())return;
    CancelRebind();
    ReconcilePhysicalReleases();
    if (MenuWidget) MenuWidget->RemoveFromParent();
    if (SkillScreenWidget && SkillScreenWidget->IsInViewport()) SkillScreenWidget->RemoveFromParent();
    if (InventoryWidget && InventoryWidget->IsInViewport()) InventoryWidget->RemoveFromParent();
    FlushPressedKeys();
    ControlState = EU01ControlState::Playing;
    bMotorLocked = false;
    if (auto* ControlledCharacter = Cast<AU01Character>(GetPawn())) ControlledCharacter->SetControlLocked(false);
    if (auto* C=Cast<AU01Character>(GetPawn()); C && C->Combat) C->Combat->SetControlPlaying(true);
    ApplyPlayingInputMode();
    UE_LOG(LogU01Control, Display, TEXT("Resume PID=%u world=%s held keys remain quarantined"), FPlatformProcess::GetCurrentProcessId(), *GetWorld()->GetPathName());
}
void AU01PlayerController::ReturnToBoot()
{
    if (IsLocalPlayerController()&&SaveSettings()) UGameplayStatics::OpenLevel(this, TEXT("/Game/AnimeMMORPG/Maps/L_Boot"));
}
void AU01PlayerController::QuitToDesktop()
{
    if (IsLocalPlayerController()&&SaveSettings()) UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

FString AU01PlayerController::GetMetricsJson() const
{
    const AU01Character* ControlledCharacter = Cast<AU01Character>(GetPawn());
    const UWorld* World = ControlledCharacter ? ControlledCharacter->GetWorld() : nullptr;
    if (!World || (World->WorldType != EWorldType::Game && World->WorldType != EWorldType::PIE) || ControlledCharacter->GetController() != this)
        return TEXT("{\"error\":\"No unambiguous owned Game/PIE U01 pawn\"}");
    auto Json = MakeShared<FJsonObject>();
    if(FParse::Param(FCommandLine::Get(),TEXT("U03R1VisibilityProbe")))if(const auto* H=Cast<AU03EncounterHUD>(GetHUD()))Json->SetObjectField(TEXT("presentation"),H->GetPresentationDiagnostics());
    auto Information=MakeShared<FJsonObject>();Information->SetBoolField(TEXT("selected"),InformationSubject.IsValid());Information->SetBoolField(TEXT("visible"),bInformationVisible);Information->SetStringField(TEXT("subject"),InformationPawn.ToString());Information->SetNumberField(TEXT("life"),InformationLife);Information->SetNumberField(TEXT("x"),InformationScreen.X);Information->SetNumberField(TEXT("y"),InformationScreen.Y);Json->SetObjectField(TEXT("informationTarget"),Information);
    if(auto* E=AU03Encounter::ForSubject(GetPawn()))
    {
        const auto S=E->GetSnapshot();auto C2=MakeShared<FJsonObject>();
        C2->SetStringField(TEXT("id"),S.Id.ToString());C2->SetNumberField(TEXT("revision"),S.Revision);C2->SetNumberField(TEXT("result"),S.Result);C2->SetNumberField(TEXT("ai"),S.AI);C2->SetNumberField(TEXT("station"),S.Station);
        C2->SetBoolField(TEXT("targetSelected"),InformationSubject.IsValid());C2->SetBoolField(TEXT("targetVisible"),bInformationVisible);C2->SetStringField(TEXT("target"),InformationPawn.ToString());C2->SetNumberField(TEXT("targetLife"),InformationLife);
        if(S.Monster){C2->SetObjectField(TEXT("monsterCombat"),S.Monster->Combat->GetDiagnostics());C2->SetObjectField(TEXT("monsterVital"),S.Monster->Vital->GetDiagnostics());C2->SetStringField(TEXT("monsterPosition"),S.Monster->GetActorLocation().ToString());}
        Json->SetObjectField(TEXT("encounter"),C2);
    }
    FString SourceSHA;
    FParse::Value(FCommandLine::Get(), TEXT("U01SourceSHA="), SourceSHA);
    Json->SetStringField(TEXT("sourceSHA"), SourceSHA.IsEmpty() ? TEXT("UNSPECIFIED") : SourceSHA);
    Json->SetStringField(TEXT("runID"), RunId);
    Json->SetStringField(TEXT("utc"), FDateTime::UtcNow().ToIso8601());
    Json->SetNumberField(TEXT("pid"), FPlatformProcess::GetCurrentProcessId());
    Json->SetStringField(TEXT("project"), FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()));
    Json->SetStringField(TEXT("world"), World->GetPathName());
    Json->SetStringField(TEXT("map"), World->GetOutermost()->GetName());
    Json->SetNumberField(TEXT("worldType"), int32(World->WorldType));
    Json->SetNumberField(TEXT("netMode"), int32(World->GetNetMode()));
    if (const FWorldContext* Context = GEngine->GetWorldContextFromWorld(World)) Json->SetStringField(TEXT("worldContext"), Context->ContextHandle.ToString());
    Json->SetNumberField(TEXT("worldSeconds"), World->GetTimeSeconds());
    Json->SetStringField(TEXT("pawn"), ControlledCharacter->GetPathName());
    Json->SetStringField(TEXT("controller"), GetPathName());
    Json->SetStringField(TEXT("owner"), GetPathNameSafe(ControlledCharacter->GetOwner()));
    Json->SetNumberField(TEXT("localRole"), int32(ControlledCharacter->GetLocalRole()));
    Json->SetNumberField(TEXT("remoteRole"), int32(ControlledCharacter->GetRemoteRole()));
    Json->SetBoolField(TEXT("locallyControlled"), ControlledCharacter->IsLocallyControlled());
    Json->SetNumberField(TEXT("localPlayers"), GetGameInstance()->GetNumLocalPlayers());
    Json->SetStringField(TEXT("capsuleCenterWorldCm"), ControlledCharacter->GetActorLocation().ToString());
    Json->SetStringField(TEXT("velocityCmPerSec"), ControlledCharacter->GetVelocity().ToString());
    Json->SetStringField(TEXT("accelerationCmPerSec2"), ControlledCharacter->GetCharacterMovement()->GetCurrentAcceleration().ToString());
    Json->SetStringField(TEXT("feetWorldCm"), ControlledCharacter->GetU01Movement()->GetActorFeetLocation().ToString());
    Json->SetNumberField(TEXT("movementMode"), int32(ControlledCharacter->GetCharacterMovement()->MovementMode));
    Json->SetBoolField(TEXT("sprinting"), ControlledCharacter->GetU01Movement()->IsSprinting());
    Json->SetStringField(TEXT("skeletalMesh"), GetPathNameSafe(ControlledCharacter->GetMesh()->GetSkeletalMeshAsset()));
    Json->SetStringField(TEXT("animClass"), GetPathNameSafe(ControlledCharacter->GetMesh()->GetAnimClass()));
    if (const auto* Anim = Cast<UU01AnimInstance>(ControlledCharacter->GetMesh()->GetAnimInstance()))
    {
        Json->SetNumberField(TEXT("animationPoseIndex"), Anim->PoseIndex);
        Json->SetBoolField(TEXT("attackPresented"),Anim->bAttackPresented);
        Json->SetNumberField(TEXT("attackPositionSeconds"),Anim->AttackPositionSeconds);
        Json->SetStringField(TEXT("presentedAction"),FString::Printf(TEXT("%llu:%llu"),Anim->PresentedLife,Anim->PresentedAction));
        Json->SetStringField(TEXT("rightHandComponentCm"),ControlledCharacter->GetMesh()->GetSocketTransform(TEXT("hand_r"),RTS_Component).GetLocation().ToString());
        Json->SetNumberField(TEXT("animationGroundSpeedCmPerSec"), Anim->GroundSpeed);
        Json->SetNumberField(TEXT("animationVerticalSpeedCmPerSec"), Anim->VerticalSpeed);
        Json->SetNumberField(TEXT("rootMotionMode"), int32(Anim->RootMotionMode));
        Json->SetStringField(TEXT("poseRootComponentCm"), ControlledCharacter->GetMesh()->GetSocketTransform(TEXT("root"), RTS_Component).GetLocation().ToString());
    }
    Json->SetNumberField(TEXT("maxSpeedCmPerSec"), ControlledCharacter->GetU01Movement()->GetMaxSpeed());
    Json->SetNumberField(TEXT("jumpCount"), ControlledCharacter->JumpCurrentCount);
    Json->SetNumberField(TEXT("gravityCmPerSec2"), ControlledCharacter->GetU01Movement()->GetGravityZ());
    Json->SetNumberField(TEXT("jumpZVelocityCmPerSec"), ControlledCharacter->GetU01Movement()->JumpZVelocity);
    Json->SetNumberField(TEXT("motorLockMask"), ControlledCharacter->GetU01Movement()->GetLockMask());
    if(ControlledCharacter->Combat)Json->SetObjectField(TEXT("combat"),ControlledCharacter->Combat->GetDiagnostics());
    Json->SetBoolField(TEXT("gateW"),ReleaseGate.Allows(EKeys::W));
    Json->SetBoolField(TEXT("gateAttack"),ReleaseGate.Allows(EKeys::LeftMouseButton));
    Json->SetNumberField(TEXT("bodyYawDegrees"),ControlledCharacter->GetActorRotation().Yaw);
    Json->SetNumberField(TEXT("motorTimeSeconds"), ControlledCharacter->GetU01Movement()->GetMotorTimeSeconds());
    Json->SetBoolField(TEXT("bufferedJump"), ControlledCharacter->GetU01Movement()->HasBufferedJump(ControlledCharacter->GetU01Movement()->GetMotorTimeSeconds()));
    Json->SetStringField(TEXT("pivotWorldCm"), ControlledCharacter->CameraPivot.ToString());
    Json->SetStringField(TEXT("desiredCameraWorldCm"), ControlledCharacter->DesiredCamera.ToString());
    Json->SetStringField(TEXT("resolvedCameraWorldCm"), PlayerCameraManager->GetCameraLocation().ToString());
    Json->SetStringField(TEXT("aimDirectionWorld"), PlayerCameraManager->GetCameraRotation().Vector().ToString());
    Json->SetStringField(TEXT("aimYawPitchDegrees"), GetControlRotation().ToString());
    Json->SetNumberField(TEXT("fovDegrees"), PlayerCameraManager->GetFOVAngle());
    Json->SetNumberField(TEXT("sweepRadiusCm"), 12);
    if (const auto* LP = GetLocalPlayer()) if (const UGameViewportClient* Viewport = LP->ViewportClient.Get())
        Json->SetNumberField(TEXT("mouseCaptureMode"), int32(Viewport->GetMouseCaptureMode()));
    Json->SetNumberField(TEXT("cameraPivotDistanceCm"), ControlledCharacter->CameraDistance);
    Json->SetNumberField(TEXT("shoulderOffsetCm"), ControlledCharacter->ShoulderOffset);
    Json->SetBoolField(TEXT("cameraHit"), ControlledCharacter->bCameraHit);
    Json->SetBoolField(TEXT("ownerMeshHidden"), ControlledCharacter->bOwnerMeshHidden);
    Json->SetBoolField(TEXT("windowActive"), IsGameWindowActive());
    Json->SetBoolField(TEXT("cursorVisible"), bShowMouseCursor);
    Json->SetBoolField(TEXT("motorLocked"), ControlledCharacter->GetU01Movement()->IsMotorLocked());
    Json->SetNumberField(TEXT("controlState"), int32(ControlState));
    Json->SetStringField(TEXT("settings"),AnimeMMORPG::U01::EncodePreferences(GetPreferences()));
    Json->SetStringField(TEXT("settingsStatus"),GetSettingsStatus());
    Json->SetBoolField(TEXT("settingsDirty"),Settings&&Settings->IsDirty());
    Json->SetNumberField(TEXT("pendingRebind"),PendingRebind);
    Json->SetStringField(TEXT("localMapping"),GetPathNameSafe(LocalMapping));
    Json->SetBoolField(TEXT("menuVisible"),MenuWidget&&MenuWidget->IsInViewport());
    if(bTrace&&MenuWidget&&MenuWidget->IsInViewport())Json->SetObjectField(TEXT("menuButtons"),MenuWidget->GetButtonDiagnostics());
    if(const auto* Input=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
    {
        int32 ContextCount=0;
        for(TObjectIterator<UInputMappingContext> It;It;++It)if(Input->HasMappingContext(*It))++ContextCount;
        Json->SetNumberField(TEXT("mappingContextCount"),ContextCount);
    }
    FString Result;
    FJsonSerializer::Serialize(Json, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Result));
    return Result;
}

bool AU01PlayerController::FixtureAllowed() const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    return IsLocalPlayerController() && GetNetMode() == NM_Standalone && GetPawn() && !AU03Encounter::ForSubject(GetPawn()) &&
        (GetWorld()->GetMapName().EndsWith(TEXT("L_CharacterCombatLab")) || GetWorld()->GetMapName().EndsWith(TEXT("L_NetworkLab")));
#endif
}

bool AU01PlayerController::HasTerrainFixtures() const
{
    return GetWorld() && GetWorld()->GetMapName().EndsWith(TEXT("L_CharacterCombatLab"));
}

void AU01PlayerController::U01FixtureReset(const FString& Station)
{
    if (!FixtureAllowed()) return;
    const FName Tag(*(TEXT("U01C_Reset_") + Station));
    TArray<AActor*> Points;
    UGameplayStatics::GetAllActorsWithTag(this, Tag, Points);
    auto* MotorPawn = Cast<AU01Character>(GetPawn());
    if (Points.Num() != 1 || !MotorPawn)
    {
        UE_LOG(LogU01Control, Warning, TEXT("Fixture reset rejected station=%s points=%d"), *Station, Points.Num());
        return;
    }
    QuarantineHeldKeys();
    FlushPressedKeys();
    MotorPawn->GetU01Movement()->ResetFixtureState();
    MotorPawn->SetActorLocation(Points[0]->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
    MotorPawn->SetActorRotation(FRotator::ZeroRotator);
    MotorPawn->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    SetControlRotation(FRotator::ZeroRotator);
    FixtureStation = Station;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(FixtureStations); ++Index)
        if (Station.Equals(FixtureStations[Index], ESearchCase::IgnoreCase))
        {
            FixtureStationIndex = Index;
            FixtureStation = FixtureStations[Index];
            break;
        }
    UE_LOG(LogU01Control, Display, TEXT("LabFixtureReset station=%s PID=%u world=%s pawn=%s positionCm=%s"),
        *Station, FPlatformProcess::GetCurrentProcessId(), *GetWorld()->GetPathName(), *MotorPawn->GetPathName(), *MotorPawn->GetActorLocation().ToString());
}

void AU01PlayerController::U01FixtureLock(const FString& Reason, bool bEnabled)
{
    if (!FixtureAllowed()) return;
    auto* MotorPawn = Cast<AU01Character>(GetPawn());
    if (!MotorPawn || (Reason != TEXT("Interacting") && Reason != TEXT("Defeated"))) return;
    if (Reason==TEXT("Interacting") && bEnabled && MotorPawn->Combat && MotorPawn->Combat->GetCombatSnapshot().bLocked)
    { UE_LOG(LogU01Control,Display,TEXT("LabFixtureLock rejected reason=CombatBusy")); return; }
    QuarantineHeldKeys();
    FlushPressedKeys();
    MotorPawn->GetU01Movement()->SetMotorLock(Reason == TEXT("Interacting") ? EU01MotorLock::Interacting : EU01MotorLock::Defeated, bEnabled);
    UE_LOG(LogU01Control, Display, TEXT("LabFixtureLock reason=%s enabled=%d mask=%d world=%s pawn=%s"),
        *Reason, bEnabled, MotorPawn->GetU01Movement()->GetLockMask(), *GetWorld()->GetPathName(), *MotorPawn->GetPathName());
}
void AU01PlayerController::ResetRunwayFixture() { U01FixtureReset(TEXT("Runway")); }
void AU01PlayerController::U02FixtureCancel(const FString& Reason)
{
    if(!FixtureAllowed())return;
    auto* C=Cast<AU01Character>(GetPawn());if(!C||!C->Combat)return;
    if(Reason.Equals(TEXT("Dodge"),ESearchCase::IgnoreCase))C->Combat->CancelAction(AnimeMMORPG::U02::ECancel::Dodge);
    else if(Reason.Equals(TEXT("Guard"),ESearchCase::IgnoreCase))C->Combat->CancelAction(AnimeMMORPG::U02::ECancel::Guard);
}
void AU01PlayerController::NextFixtureStation()
{
    FixtureStationIndex = (FixtureStationIndex + 1) % UE_ARRAY_COUNT(FixtureStations);
    U01FixtureReset(FixtureStations[FixtureStationIndex]);
}
void AU01PlayerController::ToggleInteractingFixture()
{
    if (auto* MotorPawn = Cast<AU01Character>(GetPawn()))
        U01FixtureLock(TEXT("Interacting"), (MotorPawn->GetU01Movement()->GetLockMask() & uint8(EU01MotorLock::Interacting)) == 0);
}
void AU01PlayerController::ToggleDefeatedFixture()
{
    if (auto* MotorPawn = Cast<AU01Character>(GetPawn()))
        U01FixtureLock(TEXT("Defeated"), (MotorPawn->GetU01Movement()->GetLockMask() & uint8(EU01MotorLock::Defeated)) == 0);
}
FString AU01PlayerController::GetFixtureStatus() const
{
    const auto* MotorPawn = Cast<AU01Character>(GetPawn());
    return FString::Printf(TEXT("Lab fixture: %s | Interacting=%d Defeated=%d"), *FixtureStation,
        MotorPawn ? bool(MotorPawn->GetU01Movement()->GetLockMask() & uint8(EU01MotorLock::Interacting)) : false,
        MotorPawn ? bool(MotorPawn->GetU01Movement()->GetLockMask() & uint8(EU01MotorLock::Defeated)) : false);
}

void AU01PlayerController::U01Metrics()
{
    const FString Json = GetMetricsJson();
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("U01");
    IFileManager::Get().MakeDirectory(*Directory, true);
    const FString Path = Directory / (TEXT("Metrics-") + RunId + TEXT(".json"));
    if (!FFileHelper::SaveStringToFile(Json, *Path)) UE_LOG(LogU01Control, Error, TEXT("Metrics write failed: %s"), *Path);
    UE_LOG(LogU01Control, Display, TEXT("Metrics %s"), *Json);
}

TSharedRef<FJsonObject> AU01PlayerController::GetU04InputDiagnostic() const
{
    auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("controlState"),int32(ControlState));J->SetBoolField(TEXT("motorLocked"),bMotorLocked);J->SetBoolField(TEXT("windowActive"),IsGameWindowActive());
    J->SetStringField(TEXT("controller"),GetPathName());J->SetNumberField(TEXT("yaw"),GetControlRotation().Yaw);
    TArray<TSharedPtr<FJsonValue>> Values;
    for(int32 Action:{int32(AnimeMMORPG::U01::Forward),int32(AnimeMMORPG::U01::Backward),int32(AnimeMMORPG::U01::Left),int32(AnimeMMORPG::U01::Right),int32(AnimeMMORPG::U01::Dodge)})
    {
        const FKey Binding=ControlKey(Action);auto K=MakeShared<FJsonObject>();K->SetNumberField(TEXT("bindingAction"),Action);K->SetStringField(TEXT("binding"),Binding.ToString());K->SetBoolField(TEXT("engineHeld"),IsInputKeyDown(Binding));K->SetBoolField(TEXT("gateAllows"),ReleaseGate.Allows(Binding));K->SetBoolField(TEXT("gatePressed"),ReleaseGate.IsPressedForDiagnostic(Binding));
        bool Observed=false,OSHeld=false;for(FKey Physical:AnimeMMORPG::U01::PhysicalKeys(Binding)){Observed|=ObservedKeys.Contains(Physical);OSHeld|=PhysicalDown(Physical);}K->SetBoolField(TEXT("observedPhysical"),Observed);K->SetBoolField(TEXT("osHeld"),OSHeld);Values.Add(MakeShared<FJsonValueObject>(K));
    }
    J->SetArrayField(TEXT("keys"),Values);if(const APawn* P=GetPawn()){J->SetStringField(TEXT("pawn"),P->GetPathName());J->SetStringField(TEXT("velocity"),P->GetVelocity().ToString());}return J;
}

bool AU01PlayerController::IsSkillScreenOpen() const
{
    return SkillScreenWidget && SkillScreenWidget->IsInViewport();
}

void AU01PlayerController::ToggleSkillScreen()
{
    if (!IsLocalPlayerController() || GetNetMode() == NM_DedicatedServer) return;
    if (IsSkillScreenOpen()) { CloseSkillScreen(); return; }
    if (ControlState != EU01ControlState::Playing) return;
    if (!SkillScreenWidget) SkillScreenWidget = CreateWidget<UU06SkillScreenWidget>(this, UU06SkillScreenWidget::StaticClass());
    if (!SkillScreenWidget) return;

    QuarantineHeldKeys();
    CancelRebind();
    ControlState = EU01ControlState::Menu;
    bMotorLocked = true;
    if (auto* C = Cast<AU01Character>(GetPawn()))
    {
        C->SetControlLocked(true);
        if (C->Combat) C->Combat->SetControlPlaying(false);
    }
    FlushPressedKeys();
    bShowMouseCursor = true;
    if (MenuWidget && MenuWidget->IsInViewport()) MenuWidget->RemoveFromParent();
    SkillScreenWidget->SyncFromPawnLoadout();
    SkillScreenWidget->AddToPlayerScreen(110);
    SetInputMode(FInputModeUIOnly().SetWidgetToFocus(SkillScreenWidget->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    if (auto* LP = GetLocalPlayer()) if (UGameViewportClient* Viewport = LP->ViewportClient.Get())
    {
        Viewport->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
        Viewport->SetMouseLockMode(EMouseLockMode::DoNotLock);
    }
}

void AU01PlayerController::CloseSkillScreen()
{
    if (!IsLocalPlayerController()) return;
    if (SkillScreenWidget && SkillScreenWidget->IsInViewport()) SkillScreenWidget->RemoveFromParent();
    if (ControlState != EU01ControlState::Playing) ResumePlaying();
}

bool AU01PlayerController::IsInventoryScreenOpen() const
{
    return InventoryWidget && InventoryWidget->IsInViewport();
}

void AU01PlayerController::ToggleInventoryScreen()
{
    if (!IsLocalPlayerController() || GetNetMode() == NM_DedicatedServer) return;
    if (IsInventoryScreenOpen()) { CloseInventoryScreen(); return; }
    if (ControlState != EU01ControlState::Playing) return;
    const auto* HydratedPawn = Cast<AU01Character>(GetPawn());
    if (!HydratedPawn || !HydratedPawn->Progress || !HydratedPawn->Progress->GetSummary().bHydrated) return;
    if (!InventoryWidget) InventoryWidget = CreateWidget<UU08InventoryWidget>(this, UU08InventoryWidget::StaticClass());
    if (!InventoryWidget) return;

    QuarantineHeldKeys();
    CancelRebind();
    ControlState = EU01ControlState::Menu;
    bMotorLocked = true;
    if (auto* C = Cast<AU01Character>(GetPawn()))
    {
        C->SetControlLocked(true);
        if (C->Combat) C->Combat->SetControlPlaying(false);
    }
    FlushPressedKeys();
    bShowMouseCursor = true;
    if (MenuWidget && MenuWidget->IsInViewport()) MenuWidget->RemoveFromParent();
    if (SkillScreenWidget && SkillScreenWidget->IsInViewport()) SkillScreenWidget->RemoveFromParent();
    InventoryWidget->RefreshUI();
    InventoryWidget->AddToPlayerScreen(112);
    SetInputMode(FInputModeUIOnly().SetWidgetToFocus(InventoryWidget->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    if (auto* LP = GetLocalPlayer()) if (UGameViewportClient* Viewport = LP->ViewportClient.Get())
    {
        Viewport->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
        Viewport->SetMouseLockMode(EMouseLockMode::DoNotLock);
    }
}

void AU01PlayerController::CloseInventoryScreen()
{
    if (!IsLocalPlayerController()) return;
    if (InventoryWidget && InventoryWidget->IsInViewport()) InventoryWidget->RemoveFromParent();
    if (ControlState != EU01ControlState::Playing) ResumePlaying();
}

void AU01PlayerController::SyncU08RespawnOverlay()
{
    if (!IsLocalPlayerController() || GetNetMode() == NM_DedicatedServer) return;
    const auto* CurPawn = Cast<AU01Character>(GetPawn());
    const bool bShouldShow = CurPawn && CurPawn->Progress && CurPawn->Progress->GetRespawnState().bAwaitingRespawn;
    if (bShouldShow)
    {
        if (!RespawnWidget) RespawnWidget = CreateWidget<UU08RespawnWidget>(this, UU08RespawnWidget::StaticClass());
        if (RespawnWidget && !RespawnWidget->IsInViewport())
        {
            if (SkillScreenWidget && SkillScreenWidget->IsInViewport()) SkillScreenWidget->RemoveFromParent();
            if (InventoryWidget && InventoryWidget->IsInViewport()) InventoryWidget->RemoveFromParent();
            bShowMouseCursor = true;
            RespawnWidget->RefreshUI();
            RespawnWidget->AddToPlayerScreen(120);
            SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(RespawnWidget->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        }
    }
    else if (RespawnWidget && RespawnWidget->IsInViewport())
    {
        RespawnWidget->RemoveFromParent();
        const bool bMainMenuVisible = MenuWidget && MenuWidget->IsInViewport();
        if (ControlState != EU01ControlState::Playing && !bMainMenuVisible)
        {
            ResumePlaying();
        }
        else if (ControlState == EU01ControlState::Playing)
        {
            ApplyPlayingInputMode();
        }
    }
}

void AU01PlayerController::SyncU09Overlays()
{
    if (!IsLocalPlayerController() || GetNetMode() == NM_DedicatedServer || !GetWorld()) return;
    const AU09DungeonStateActor* FoundState = nullptr;
    for (TActorIterator<AU09DungeonStateActor> It(GetWorld()); It; ++It)
    {
        if (*It) { FoundState = *It; break; }
    }
    const bool bShouldShow = !bDungeonResultDismissed && FoundState && FoundState->Stage == EU09DungeonStage::Cleared && FoundState->SharedResult.bCleared;
    if (bShouldShow)
    {
        if (!DungeonResultWidget) DungeonResultWidget = CreateWidget<UU09DungeonResultWidget>(this, UU09DungeonResultWidget::StaticClass());
        if (DungeonResultWidget && !DungeonResultWidget->IsInViewport())
        {
            bShowMouseCursor = true;
            DungeonResultWidget->RefreshUI();
            DungeonResultWidget->AddToPlayerScreen(125);
            SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(DungeonResultWidget->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        }
    }

    const AU09PvPStateActor* FoundPvP = nullptr;
    for (TActorIterator<AU09PvPStateActor> It(GetWorld()); It; ++It)
    {
        if (*It) { FoundPvP = *It; break; }
    }
    const bool bShowPvP = !bPvPResultDismissed && FoundPvP && FoundPvP->MatchState == EU09PvPMatchState::Finished && !FoundPvP->FighterResults.IsEmpty();
    if (bShowPvP)
    {
        if (!PvPResultWidget) PvPResultWidget = CreateWidget<UU09PvPResultWidget>(this, UU09PvPResultWidget::StaticClass());
        if (PvPResultWidget && !PvPResultWidget->IsInViewport())
        {
            bShowMouseCursor = true;
            PvPResultWidget->RefreshUI();
            PvPResultWidget->AddToPlayerScreen(126);
            SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(PvPResultWidget->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        }
    }
}

void AU01PlayerController::PawnLeavingGame()
{
    if (GetPawn() && UU09PvPMatchSubsystem::ShouldPreservePawnOnDisconnect(GetPawn()))
    {
        UnPossess();
        return;
    }
    Super::PawnLeavingGame();
}

void AU01PlayerController::DismissU09PvPResultOverlay()
{
    bPvPResultDismissed = true;
    if (PvPResultWidget && PvPResultWidget->IsInViewport())
        PvPResultWidget->RemoveFromParent();
    if (ControlState != EU01ControlState::Playing) ResumePlaying();
    else ApplyPlayingInputMode();
}

void AU01PlayerController::ServerRequestPvPForfeit_Implementation()
{
    if (!HasAuthority() || !GetWorld()) return;
    if (auto* PvP = GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())
    {
        PvP->RequestForfeitAuthority(Cast<AU01Character>(GetPawn()), GetWorld()->GetTimeSeconds());
    }
}

void AU01PlayerController::ServerRequestPvPPrepBuild_Implementation(uint8 NewSpec, const TArray<uint32>& NewSlots)
{
    if (!HasAuthority() || !GetWorld()) return;
    if (auto* PvP = GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())
    {
        FString Err;
        PvP->TryApplyPrepBuildSwitch(Cast<AU01Character>(GetPawn()), static_cast<AnimeMMORPG::U06::ESpecTag>(NewSpec), NewSlots, Err);
    }
}

void AU01PlayerController::ServerRequestReturnToHub_Implementation()
{
    if (!HasAuthority() || !GetWorld()) return;
    if (auto* PvP = GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>())
    {
        PvP->HandleReturnToHubRequest(Cast<AU01Character>(GetPawn()), GetWorld()->GetTimeSeconds());
    }
}

void AU01PlayerController::DismissU09DungeonResultOverlay()
{
    bDungeonResultDismissed = true;
    if (DungeonResultWidget && DungeonResultWidget->IsInViewport())
        DungeonResultWidget->RemoveFromParent();
    if (ControlState != EU01ControlState::Playing) ResumePlaying();
    else ApplyPlayingInputMode();
}

void AU01PlayerController::ServerSparringAction_Implementation(uint8 ActionKind, uint8 RuleSet)
{
    if (!HasAuthority()) return;
    AU06SparringArena* Arena = AU06SparringArena::GetActive(GetWorld());
    if (!Arena || AU06SparringArena::ForSubject(GetPawn()) != Arena) return;
    const double Now = GetWorld()->GetTimeSeconds();
    if (ActionKind == 0)
        Arena->SetRuleSet(RuleSet == uint8(AnimeMMORPG::U06::ERuleSet::PvP) ? AnimeMMORPG::U06::ERuleSet::PvP : AnimeMMORPG::U06::ERuleSet::PvE);
    else if (ActionKind == 1)
        Arena->StartRound(Now);
    else if (ActionKind == 2)
        Arena->ReturnToStaging(Now);
}
