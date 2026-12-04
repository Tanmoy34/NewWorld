// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "CameraManagerComponent.generated.h"

class UCameraComponent;
class UInputAction;
class USpringArmComponent;

/** Which end of the zoom range the camera is currently sitting in. */
UENUM(BlueprintType)
enum class ECivSimCameraMode : uint8
{
	/** Close in, perspective, character-scale play. */
	Ground,
	/** Pulled out, flat and orthographic, strategic play. */
	Map
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCivSimCameraModeChanged, ECivSimCameraMode, NewMode, ECivSimCameraMode, PreviousMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCivSimCameraZoomChanged, float, NormalizedZoom);

/**
 * The single owner of the player's camera behaviour.
 *
 * Zoom is one scalar - the camera distance - from which the spring arm length, the pitch
 * and the projection mode are derived, so there is no discrete switch between a third
 * person view and a strategic map; pulling the wheel back flattens the camera and hands
 * over to an orthographic projection on the way out.
 *
 * On top of that the component orbits the boom around the pawn while the orbit keys are held.
 *
 * Attach to a pawn that already has a spring arm with a camera on it. The components are
 * found automatically, or can be pinned by tag when the pawn has more than one of either.
 */
UCLASS(ClassGroup = (CivSim), meta = (BlueprintSpawnableComponent), DisplayName = "Camera Manager Component")
class CIVSIM_API UCameraManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCameraManagerComponent();

	//~ Zoom input

	/**
	 * Feed one frame of wheel input. Positive zooms in, negative zooms out, matching the
	 * raw Mouse Wheel Axis value. Bind this to the Triggered pin of an Axis1D input action.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera|Zoom")
	void AddZoomInput(float AxisValue);

	//~ Zoom queries and direct control

	/** Current zoom as 0 (fully zoomed in) to 1 (fully zoomed out), following the eased curve. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Camera|Zoom")
	float GetNormalizedZoom() const;

	/** Drives the camera toward a 0-to-1 zoom position. Use bInstant to skip the glide. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera|Zoom")
	void SetNormalizedZoom(float NormalizedZoom, bool bInstant = false);

	UFUNCTION(BlueprintPure, Category = "CivSim|Camera|Zoom")
	ECivSimCameraMode GetCameraMode() const { return CameraMode; }

	/** Jumps the camera to the near or far end of the range, for a map-mode hotkey or button. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera|Zoom")
	void SetCameraMode(ECivSimCameraMode NewMode, bool bInstant = false);

	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera|Zoom")
	void ToggleCameraMode(bool bInstant = false);

	/** Finishes any in-flight glide immediately. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera|Zoom")
	void SnapToTargetZoom();

	/** Re-clamps the range and re-applies the pose after the tuning values have been changed. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera")
	void RefreshTuning();

	//~ Orbit

	/** Turns the orbit keys on and off without removing the component. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera|Orbit")
	void SetOrbitEnabled(bool bEnabled);

	/** Returns the boom to the yaw it started the game with. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera|Orbit")
	void ResetOrbit();

	/** The boom's current yaw, in degrees. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Camera|Orbit")
	float GetOrbitYaw() const { return OrbitYaw; }

	//~ UI access helpers

	/** Finds the camera manager on the local player's pawn. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Camera", meta = (WorldContext = "WorldContextObject"))
	static UCameraManagerComponent* GetPlayerCameraManagerComponent(const UObject* WorldContextObject);

	/** Toggles between ground and map view on the local player's camera. Safe to call straight from a widget button. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Camera", meta = (WorldContext = "WorldContextObject"))
	static bool ToggleMapViewForPlayer(const UObject* WorldContextObject, bool bInstant = false);

	//~ Events

	/** Fires when the camera crosses between Ground and Map. Swap input contexts and overlays here. */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Camera")
	FCivSimCameraModeChanged OnCameraModeChanged;

	/** Fires whenever the eased zoom value moves, for scaling world-space icons and overlays. */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Camera")
	FCivSimCameraZoomChanged OnZoomChanged;

	//~ Editor tuning. Shown on the component in the Details panel and readable from Blueprint.

	/** Closest the camera can come to the pawn, in cm. Raise this if zoom-in gets too tight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom", meta = (ClampMin = "50.0", UIMin = "100.0", UIMax = "8000.0"))
	float MinZoomDistance = 1000.f;

	/** Furthest the camera can pull back, in cm. This is the strategic map altitude. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom", meta = (ClampMin = "100.0", UIMin = "1000.0", UIMax = "200000.0"))
	float MaxZoomDistance = 30000.f;

	/** Spring arm length when play starts, in cm. This replaces the short length authored on the arm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom", meta = (ClampMin = "50.0", UIMin = "400.0", UIMax = "20000.0"))
	float StartingZoomDistance = 2200.f;

	/**
	 * Distance multiplier per wheel notch. Lower is finer. 1.1 is a small step, 1.3 is a big one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom", meta = (ClampMin = "1.01", UIMin = "1.02", UIMax = "2.0"))
	float ZoomStepFactor = 1.12f;

	/** How quickly the camera chases the target distance. Higher is snappier. 0 disables the glide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom", meta = (ClampMin = "0.0", UIMax = "30.0"))
	float ZoomInterpSpeed = 9.f;

	/** Spring arm pitch at full zoom in, in degrees. Negative looks down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Pitch", meta = (ClampMin = "-90.0", ClampMax = "0.0"))
	float GroundPitch = -40.f;

	/** Spring arm pitch at full zoom out. -90 is straight down, the flat map look. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Pitch", meta = (ClampMin = "-90.0", ClampMax = "0.0"))
	float MapPitch = -90.f;

	/** Normalized zoom at which the camera begins tipping toward flat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Pitch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FlattenStartZoom = 0.35f;

	/** Normalized zoom by which the camera is fully flat. Keep this below the ortho threshold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Pitch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FlattenEndZoom = 0.6f;

	/** Hand the camera over to an orthographic projection at the far end of the range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Projection")
	bool bUseOrthographicAtMapZoom = true;

	/** Normalized zoom at which the projection flips to orthographic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OrthographicEnterZoom = 0.65f;

	/**
	 * Normalized zoom at which it flips back to perspective. Kept below the enter threshold
	 * so hovering on the boundary cannot flicker between projections.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OrthographicExitZoom = 0.55f;

	/** Far clip for the orthographic projection. Ortho needs this set generously or the world vanishes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Projection", meta = (ClampMin = "1000.0"))
	float OrthographicFarClipPlane = 500000.f;

	/** Normalized zoom at or above which the camera reports Map mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MapModeEnterZoom = 0.65f;

	/** Normalized zoom at or below which it reports Ground mode again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Zoom|Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MapModeExitZoom = 0.5f;

	/** Degrees per second the boom sweeps while an orbit key is held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Orbit", meta = (ClampMin = "0.0", UIMax = "360.0"))
	float OrbitSpeed = 90.f;

	/** Seconds the orbit takes to reach full speed and to coast back to a stop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Orbit", meta = (ClampMin = "0.0"))
	float OrbitSmoothingTime = 0.15f;

	/** Held to orbit counter-clockwise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Orbit")
	FKey OrbitLeftKey = EKeys::Q;

	/** Held to orbit clockwise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Orbit")
	FKey OrbitRightKey = EKeys::E;

	/** Tag identifying the spring arm, when the pawn has more than one. Empty takes the first found. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Setup")
	FName SpringArmTag;

	/** Tag identifying the camera, when the pawn has more than one. Empty takes the first found. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Setup")
	FName CameraTag;

	/**
	 * Optional Axis1D action bound automatically on possession. Leave unset and call
	 * AddZoomInput from the pawn's input graph instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Camera|Setup")
	TObjectPtr<UInputAction> ZoomAction;

	/**
	 * Pose the boom at StartingZoomDistance in the editor viewport so the framing can be
	 * judged without pressing Play. Affects the preview only, never the packaged game.
	 */
	UPROPERTY(EditAnywhere, Category = "CivSim|Camera|Setup")
	bool bPreviewInEditor = true;

protected:
	virtual void BeginPlay() override;
	virtual void OnRegister() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	/** Poses the preview actor's boom so the editor viewport matches what play will look like. */
	void ApplyEditorPreview();

	void ResolveCameraComponents();
	bool TryBindZoomAction();
	void TickZoom(float DeltaTime);
	void TickOrbit(float DeltaTime);
	void ApplyZoom(float Distance, float NormalizedZoom);
	void ApplyArmRotation(float Pitch);
	void UpdateCameraMode(float NormalizedZoom);

	/** Maps a distance in cm onto 0-to-1. Logarithmic, so it is the inverse of multiplicative stepping. */
	float DistanceToNormalized(float Distance) const;
	float NormalizedToDistance(float NormalizedZoom) const;

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	/** Where the wheel has asked the camera to go. */
	float TargetZoomDistance = 0.f;

	/** Where the camera actually is this frame, chasing the target. */
	float CurrentZoomDistance = 0.f;

	ECivSimCameraMode CameraMode = ECivSimCameraMode::Ground;

	/** Boom pitch this frame, owned by the zoom and reapplied whenever the orbit moves. */
	float CurrentPitch = 0.f;

	/** Boom yaw this frame, owned by the orbit. */
	float OrbitYaw = 0.f;

	/** Yaw captured on BeginPlay, restored by ResetOrbit. */
	float DefaultYaw = 0.f;

	/** Current smoothed orbit rate, in degrees per second. */
	float CurrentOrbitRate = 0.f;

	bool bOrbitEnabled = true;

	/** Spring arm collision probing, restored when leaving map mode. */
	bool bCachedDoCollisionTest = true;

	FTimerHandle BindRetryHandle;
	int32 BindAttempts = 0;
};

/**
 * Adds a camera manager to the local pawn at play, so the Blueprint character
 * does not need camera nodes of its own.
 */
UCLASS()
class CIVSIM_API UCivSimCameraSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return false; }
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
};
