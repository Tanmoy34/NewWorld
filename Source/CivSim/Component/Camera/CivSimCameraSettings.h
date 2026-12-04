// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "CivSimCameraSettings.generated.h"

class UCameraManagerComponent;

/**
 * Camera tuning, surfaced under Project Settings > Game > CivSim Camera.
 *
 * The camera manager attaches itself from C++ and so never appears in the Blueprint's
 * component list; these are the values it reads on possession, editable in the editor
 * and saved to DefaultGame.ini. Editing them during play pushes straight to the live camera.
 */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "CivSim Camera"))
class CIVSIM_API UCivSimCameraSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Closest the camera can come to the pawn, in cm. Raise this if zoom-in gets too tight. */
	UPROPERTY(EditAnywhere, config, Category = "Zoom", meta = (ClampMin = "50.0", UIMin = "100.0", UIMax = "8000.0"))
	float MinZoomDistance = 1000.f;

	/** Furthest the camera can pull back, in cm. This is the strategic map altitude. */
	UPROPERTY(EditAnywhere, config, Category = "Zoom", meta = (ClampMin = "100.0", UIMin = "1000.0", UIMax = "200000.0"))
	float MaxZoomDistance = 30000.f;

	/** Spring arm length when play starts, in cm. This replaces the short length authored on the arm. */
	UPROPERTY(EditAnywhere, config, Category = "Zoom", meta = (ClampMin = "50.0", UIMin = "400.0", UIMax = "20000.0"))
	float StartingZoomDistance = 2200.f;

	/** Distance multiplier per wheel notch. Lower is finer. 1.1 is a small step, 1.3 is a big one. */
	UPROPERTY(EditAnywhere, config, Category = "Zoom", meta = (ClampMin = "1.01", UIMin = "1.02", UIMax = "2.0"))
	float ZoomStepFactor = 1.12f;

	/** How quickly the camera chases the target distance. Higher is snappier. 0 disables the glide. */
	UPROPERTY(EditAnywhere, config, Category = "Zoom", meta = (ClampMin = "0.0", UIMax = "30.0"))
	float ZoomInterpSpeed = 9.f;

	/** Spring arm pitch at full zoom in, in degrees. Negative looks down. */
	UPROPERTY(EditAnywhere, config, Category = "Pitch", meta = (ClampMin = "-90.0", ClampMax = "0.0"))
	float GroundPitch = -40.f;

	/** Spring arm pitch at full zoom out. -90 is straight down, the flat map look. */
	UPROPERTY(EditAnywhere, config, Category = "Pitch", meta = (ClampMin = "-90.0", ClampMax = "0.0"))
	float MapPitch = -90.f;

	/** Normalized zoom at which the camera begins tipping toward flat. */
	UPROPERTY(EditAnywhere, config, Category = "Pitch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FlattenStartZoom = 0.35f;

	/** Normalized zoom by which the camera is fully flat. Keep this below the ortho threshold. */
	UPROPERTY(EditAnywhere, config, Category = "Pitch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FlattenEndZoom = 0.6f;

	/** Hand the camera over to an orthographic projection at the far end of the range. */
	UPROPERTY(EditAnywhere, config, Category = "Projection")
	bool bUseOrthographicAtMapZoom = true;

	/** Normalized zoom at which the projection flips to orthographic. */
	UPROPERTY(EditAnywhere, config, Category = "Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OrthographicEnterZoom = 0.65f;

	/** Normalized zoom at which it flips back to perspective. Kept below the enter threshold so the boundary cannot flicker. */
	UPROPERTY(EditAnywhere, config, Category = "Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OrthographicExitZoom = 0.55f;

	/** Far clip for the orthographic projection. Ortho needs this set generously or the world vanishes. */
	UPROPERTY(EditAnywhere, config, Category = "Projection", meta = (ClampMin = "1000.0"))
	float OrthographicFarClipPlane = 500000.f;

	/** Normalized zoom at or above which the camera reports Map mode. */
	UPROPERTY(EditAnywhere, config, Category = "Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MapModeEnterZoom = 0.65f;

	/** Normalized zoom at or below which it reports Ground mode again. */
	UPROPERTY(EditAnywhere, config, Category = "Projection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MapModeExitZoom = 0.5f;

	/** Degrees per second the boom sweeps while an orbit key is held. */
	UPROPERTY(EditAnywhere, config, Category = "Orbit", meta = (ClampMin = "0.0", UIMax = "360.0"))
	float OrbitSpeed = 90.f;

	/** Seconds the orbit takes to reach full speed and to coast back to a stop. */
	UPROPERTY(EditAnywhere, config, Category = "Orbit", meta = (ClampMin = "0.0"))
	float OrbitSmoothingTime = 0.15f;

	/** Held to orbit counter-clockwise. */
	UPROPERTY(EditAnywhere, config, Category = "Orbit")
	FKey OrbitLeftKey = EKeys::Q;

	/** Held to orbit clockwise. */
	UPROPERTY(EditAnywhere, config, Category = "Orbit")
	FKey OrbitRightKey = EKeys::E;

	/** Copies every value onto a camera manager. */
	void ApplyTo(UCameraManagerComponent& CameraManager) const;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
