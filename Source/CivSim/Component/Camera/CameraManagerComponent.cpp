// Fill out your copyright notice in the Description page of Project Settings.

#include "CameraManagerComponent.h"

#include "Camera/CameraComponent.h"
#include "CivSim.h"
#include "CivSimCameraSettings.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	/** Possession can land after BeginPlay, so auto-binding retries for a short while. */
	constexpr int32 MaxBindAttempts = 20;
	constexpr float BindRetryInterval = 0.1f;
}

UCameraManagerComponent::UCameraManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UCameraManagerComponent::BeginPlay()
{
	Super::BeginPlay();

	// The component is attached from C++ rather than authored on the pawn, so the editable
	// copy of these values lives in Project Settings > Game > CivSim Camera.
	if (const UCivSimCameraSettings* Settings = GetDefault<UCivSimCameraSettings>())
	{
		Settings->ApplyTo(*this);
	}

	MaxZoomDistance = FMath::Max(MaxZoomDistance, MinZoomDistance + 1.f);

	ResolveCameraComponents();
	if (!SpringArm)
	{
		UE_LOG(LogCivSim, Error,
			TEXT("CameraManagerComponent on %s found no spring arm; zoom and orbit are disabled."),
			*GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}

	bCachedDoCollisionTest = SpringArm->bDoCollisionTest;

	// Keep the angle the spring arm was authored at. Flattening lerps away from that as the player zooms out.
	const float AuthoredPitch = SpringArm->GetRelativeRotation().Pitch;
	if (AuthoredPitch < -1.f)
	{
		GroundPitch = AuthoredPitch;
	}

	// A boom that inherits the pawn's rotation would fight the orbit every time the pawn turns,
	// so detach it from the pawn while holding the angle it is pointing at right now.
	const FRotator AuthoredWorldRotation = SpringArm->GetComponentRotation();
	SpringArm->SetUsingAbsoluteRotation(true);
	SpringArm->SetWorldRotation(AuthoredWorldRotation);

	OrbitYaw = AuthoredWorldRotation.Yaw;
	DefaultYaw = OrbitYaw;
	CurrentPitch = AuthoredWorldRotation.Pitch;

	TargetZoomDistance = FMath::Clamp(StartingZoomDistance, MinZoomDistance, MaxZoomDistance);
	CurrentZoomDistance = TargetZoomDistance;
	const float NormalizedZoom = DistanceToNormalized(CurrentZoomDistance);
	ApplyZoom(CurrentZoomDistance, NormalizedZoom);

	// Seed the mode without broadcasting a change the listener could not have subscribed to yet.
	CameraMode = NormalizedZoom >= MapModeEnterZoom ? ECivSimCameraMode::Map : ECivSimCameraMode::Ground;

	if (!ZoomAction)
	{
		ZoomAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/TopDown/MY_staff/INput/IA_zoom.IA_zoom"));
	}

	if (ZoomAction && !TryBindZoomAction())
	{
		GetWorld()->GetTimerManager().SetTimer(
			BindRetryHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (TryBindZoomAction() || ++BindAttempts >= MaxBindAttempts)
				{
					GetWorld()->GetTimerManager().ClearTimer(BindRetryHandle);
					if (BindAttempts >= MaxBindAttempts)
					{
						UE_LOG(LogCivSim, Warning,
							TEXT("CameraManagerComponent on %s could not bind its zoom action; call AddZoomInput from Blueprint instead."),
							*GetNameSafe(GetOwner()));
					}
				}
			}),
			BindRetryInterval,
			true);
	}
}

void UCameraManagerComponent::OnRegister()
{
	Super::OnRegister();

	const UWorld* World = GetWorld();
	if (World && !World->IsGameWorld())
	{
		ApplyEditorPreview();
	}
}

#if WITH_EDITOR
void UCameraManagerComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	ApplyEditorPreview();
}
#endif

void UCameraManagerComponent::ApplyEditorPreview()
{
	// The Blueprint viewport spawns its own throwaway actor, so posing it here shows the
	// real framing without writing anything back to the asset.
	if (!bPreviewInEditor)
	{
		return;
	}

	ResolveCameraComponents();
	if (!SpringArm)
	{
		return;
	}

	MaxZoomDistance = FMath::Max(MaxZoomDistance, MinZoomDistance + 1.f);

	const FRotator AuthoredRotation = SpringArm->GetComponentRotation();
	OrbitYaw = AuthoredRotation.Yaw;
	CurrentPitch = AuthoredRotation.Pitch;

	TargetZoomDistance = FMath::Clamp(StartingZoomDistance, MinZoomDistance, MaxZoomDistance);
	CurrentZoomDistance = TargetZoomDistance;
	ApplyZoom(CurrentZoomDistance, DistanceToNormalized(CurrentZoomDistance));
}

void UCameraManagerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!SpringArm)
	{
		return;
	}

	TickZoom(DeltaTime);
	TickOrbit(DeltaTime);
}

void UCameraManagerComponent::TickZoom(float DeltaTime)
{
	const float PreviousDistance = CurrentZoomDistance;
	CurrentZoomDistance = ZoomInterpSpeed > 0.f
		? FMath::FInterpTo(CurrentZoomDistance, TargetZoomDistance, DeltaTime, ZoomInterpSpeed)
		: TargetZoomDistance;

	// Settle exactly on the target so the camera stops rather than creeping forever.
	if (FMath::IsNearlyEqual(CurrentZoomDistance, TargetZoomDistance, 0.5f))
	{
		CurrentZoomDistance = TargetZoomDistance;
	}

	if (FMath::IsNearlyEqual(CurrentZoomDistance, PreviousDistance))
	{
		return;
	}

	const float NormalizedZoom = DistanceToNormalized(CurrentZoomDistance);
	ApplyZoom(CurrentZoomDistance, NormalizedZoom);
	UpdateCameraMode(NormalizedZoom);
	OnZoomChanged.Broadcast(NormalizedZoom);
}

void UCameraManagerComponent::TickOrbit(float DeltaTime)
{
	float TargetRate = 0.f;
	if (bOrbitEnabled)
	{
		const APawn* Pawn = Cast<APawn>(GetOwner());
		if (const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr)
		{
			const bool bLeft = OrbitLeftKey.IsValid() && PC->IsInputKeyDown(OrbitLeftKey);
			const bool bRight = OrbitRightKey.IsValid() && PC->IsInputKeyDown(OrbitRightKey);
			TargetRate = (bRight ? OrbitSpeed : 0.f) - (bLeft ? OrbitSpeed : 0.f);
		}
	}

	if (OrbitSmoothingTime > KINDA_SMALL_NUMBER)
	{
		CurrentOrbitRate = FMath::FInterpTo(CurrentOrbitRate, TargetRate, DeltaTime, 1.f / OrbitSmoothingTime);
	}
	else
	{
		CurrentOrbitRate = TargetRate;
	}

	if (FMath::IsNearlyZero(CurrentOrbitRate, 0.01f))
	{
		CurrentOrbitRate = 0.f;
		return;
	}

	OrbitYaw += CurrentOrbitRate * DeltaTime;
	ApplyArmRotation(CurrentPitch);
}

void UCameraManagerComponent::AddZoomInput(float AxisValue)
{
	if (FMath::IsNearlyZero(AxisValue) || !SpringArm)
	{
		return;
	}

	// Multiplicative: one notch covers the same apparent amount at every distance.
	const float Step = FMath::Pow(ZoomStepFactor, -AxisValue);
	TargetZoomDistance = FMath::Clamp(TargetZoomDistance * Step, MinZoomDistance, MaxZoomDistance);
}

float UCameraManagerComponent::GetNormalizedZoom() const
{
	return DistanceToNormalized(CurrentZoomDistance);
}

void UCameraManagerComponent::SetNormalizedZoom(float NormalizedZoom, bool bInstant)
{
	TargetZoomDistance = NormalizedToDistance(NormalizedZoom);
	if (bInstant)
	{
		SnapToTargetZoom();
	}
}

void UCameraManagerComponent::SetCameraMode(ECivSimCameraMode NewMode, bool bInstant)
{
	SetNormalizedZoom(NewMode == ECivSimCameraMode::Map ? 1.f : 0.f, bInstant);
}

void UCameraManagerComponent::ToggleCameraMode(bool bInstant)
{
	SetCameraMode(CameraMode == ECivSimCameraMode::Map ? ECivSimCameraMode::Ground : ECivSimCameraMode::Map, bInstant);
}

void UCameraManagerComponent::SnapToTargetZoom()
{
	if (!SpringArm)
	{
		return;
	}

	CurrentZoomDistance = TargetZoomDistance;
	const float NormalizedZoom = DistanceToNormalized(CurrentZoomDistance);
	ApplyZoom(CurrentZoomDistance, NormalizedZoom);
	UpdateCameraMode(NormalizedZoom);
	OnZoomChanged.Broadcast(NormalizedZoom);
}

void UCameraManagerComponent::RefreshTuning()
{
	if (!SpringArm)
	{
		return;
	}

	MaxZoomDistance = FMath::Max(MaxZoomDistance, MinZoomDistance + 1.f);
	TargetZoomDistance = FMath::Clamp(TargetZoomDistance, MinZoomDistance, MaxZoomDistance);
	CurrentZoomDistance = FMath::Clamp(CurrentZoomDistance, MinZoomDistance, MaxZoomDistance);

	const float NormalizedZoom = DistanceToNormalized(CurrentZoomDistance);
	ApplyZoom(CurrentZoomDistance, NormalizedZoom);
	UpdateCameraMode(NormalizedZoom);
	OnZoomChanged.Broadcast(NormalizedZoom);
}

void UCameraManagerComponent::SetOrbitEnabled(bool bEnabled)
{
	bOrbitEnabled = bEnabled;
}

void UCameraManagerComponent::ResetOrbit()
{
	if (!SpringArm)
	{
		return;
	}

	CurrentOrbitRate = 0.f;
	OrbitYaw = DefaultYaw;
	ApplyArmRotation(CurrentPitch);
}

void UCameraManagerComponent::ApplyZoom(float Distance, float NormalizedZoom)
{
	SpringArm->TargetArmLength = Distance;

	const float FlattenAlpha = FMath::GetMappedRangeValueClamped(
		FVector2D(FlattenStartZoom, FMath::Max(FlattenEndZoom, FlattenStartZoom + KINDA_SMALL_NUMBER)),
		FVector2D(0.f, 1.f),
		NormalizedZoom);

	ApplyArmRotation(FMath::Lerp(GroundPitch, MapPitch, FlattenAlpha));

	// Past the point where the camera starts tipping, the arm is long enough that terrain
	// probing would yank it to the ground every frame.
	const bool bWantCollisionTest = bCachedDoCollisionTest && NormalizedZoom <= FlattenStartZoom;
	if (SpringArm->bDoCollisionTest != bWantCollisionTest)
	{
		SpringArm->bDoCollisionTest = bWantCollisionTest;
	}

	if (!Camera)
	{
		return;
	}

	const bool bIsOrthographic = Camera->ProjectionMode == ECameraProjectionMode::Orthographic;
	const bool bWantOrthographic = bUseOrthographicAtMapZoom
		&& (bIsOrthographic ? NormalizedZoom > OrthographicExitZoom : NormalizedZoom >= OrthographicEnterZoom);

	if (bWantOrthographic)
	{
		// Match the width the perspective frustum covered at this distance, so the handover
		// between projections is invisible rather than a pop.
		const float HalfFovRadians = FMath::DegreesToRadians(FMath::Clamp(Camera->FieldOfView, 1.f, 179.f) * 0.5f);
		Camera->SetOrthoWidth(FMath::Max(2.f * Distance * FMath::Tan(HalfFovRadians), 1.f));
		Camera->OrthoFarClipPlane = OrthographicFarClipPlane;

		if (!bIsOrthographic)
		{
			Camera->SetProjectionMode(ECameraProjectionMode::Orthographic);
		}
	}
	else if (bIsOrthographic)
	{
		Camera->SetProjectionMode(ECameraProjectionMode::Perspective);
	}
}

void UCameraManagerComponent::ApplyArmRotation(float Pitch)
{
	CurrentPitch = Pitch;
	SpringArm->SetWorldRotation(FRotator(CurrentPitch, OrbitYaw, 0.f));
}

void UCameraManagerComponent::UpdateCameraMode(float NormalizedZoom)
{
	const ECivSimCameraMode NewMode = CameraMode == ECivSimCameraMode::Map
		? (NormalizedZoom <= MapModeExitZoom ? ECivSimCameraMode::Ground : ECivSimCameraMode::Map)
		: (NormalizedZoom >= MapModeEnterZoom ? ECivSimCameraMode::Map : ECivSimCameraMode::Ground);

	if (NewMode == CameraMode)
	{
		return;
	}

	const ECivSimCameraMode PreviousMode = CameraMode;
	CameraMode = NewMode;
	OnCameraModeChanged.Broadcast(NewMode, PreviousMode);
}

float UCameraManagerComponent::DistanceToNormalized(float Distance) const
{
	// Logarithmic, the inverse of the multiplicative stepping in AddZoomInput, so a notch
	// always moves the normalized value by the same amount.
	const float Range = FMath::Loge(MaxZoomDistance / MinZoomDistance);
	if (Range <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	return FMath::Clamp(FMath::Loge(Distance / MinZoomDistance) / Range, 0.f, 1.f);
}

float UCameraManagerComponent::NormalizedToDistance(float NormalizedZoom) const
{
	const float Clamped = FMath::Clamp(NormalizedZoom, 0.f, 1.f);
	return MinZoomDistance * FMath::Pow(MaxZoomDistance / MinZoomDistance, Clamped);
}

void UCameraManagerComponent::ResolveCameraComponents()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	TArray<USpringArmComponent*> SpringArms;
	Owner->GetComponents(SpringArms);
	for (USpringArmComponent* Candidate : SpringArms)
	{
		if (SpringArmTag.IsNone() || Candidate->ComponentHasTag(SpringArmTag))
		{
			SpringArm = Candidate;
			break;
		}
	}

	TArray<UCameraComponent*> Cameras;
	Owner->GetComponents(Cameras);
	for (UCameraComponent* Candidate : Cameras)
	{
		if (CameraTag.IsNone() || Candidate->ComponentHasTag(CameraTag))
		{
			Camera = Candidate;
			break;
		}
	}

	if (!Camera)
	{
		UE_LOG(LogCivSim, Warning,
			TEXT("CameraManagerComponent on %s found no camera; distance, pitch and orbit will drive but the projection will not switch."),
			*GetNameSafe(Owner));
	}
}

bool UCameraManagerComponent::TryBindZoomAction()
{
	APawn* OwningPawn = Cast<APawn>(GetOwner());
	if (!OwningPawn || !ZoomAction)
	{
		return false;
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(OwningPawn->InputComponent);
	if (!EnhancedInput)
	{
		if (const APlayerController* Controller = Cast<APlayerController>(OwningPawn->GetController()))
		{
			EnhancedInput = Cast<UEnhancedInputComponent>(Controller->InputComponent);
		}
	}

	if (!EnhancedInput)
	{
		return false;
	}

	EnhancedInput->BindActionValueLambda(ZoomAction, ETriggerEvent::Triggered,
		[this](const FInputActionValue& Value)
		{
			AddZoomInput(Value.Get<float>());
		});

	return true;
}

UCameraManagerComponent* UCameraManagerComponent::GetPlayerCameraManagerComponent(const UObject* WorldContextObject)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UCameraManagerComponent>() : nullptr;
}

bool UCameraManagerComponent::ToggleMapViewForPlayer(const UObject* WorldContextObject, bool bInstant)
{
	UCameraManagerComponent* Manager = GetPlayerCameraManagerComponent(WorldContextObject);
	if (!Manager)
	{
		UE_LOG(LogCivSim, Warning, TEXT("ToggleMapViewForPlayer: the player pawn has no CameraManagerComponent."));
		return false;
	}

	Manager->ToggleCameraMode(bInstant);
	return Manager->GetCameraMode() == ECivSimCameraMode::Map;
}

void UCivSimCameraSubsystem::Tick(float DeltaTime)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!Pawn || Pawn->FindComponentByClass<UCameraManagerComponent>())
	{
		return;
	}

	UCameraManagerComponent* CameraManager = NewObject<UCameraManagerComponent>(Pawn, TEXT("CameraManager"));
	CameraManager->RegisterComponent();
	UE_LOG(LogCivSim, Log, TEXT("Attached camera manager to %s. Start distance %.0f cm."), *GetNameSafe(Pawn), CameraManager->StartingZoomDistance);
}

TStatId UCivSimCameraSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCivSimCameraSubsystem, STATGROUP_Tickables);
}

bool UCivSimCameraSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}
