// Fill out your copyright notice in the Description page of Project Settings.

#include "CivSimCameraSettings.h"

#include "CameraManagerComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

void UCivSimCameraSettings::ApplyTo(UCameraManagerComponent& CameraManager) const
{
	CameraManager.MinZoomDistance = MinZoomDistance;
	CameraManager.MaxZoomDistance = MaxZoomDistance;
	CameraManager.StartingZoomDistance = StartingZoomDistance;
	CameraManager.ZoomStepFactor = ZoomStepFactor;
	CameraManager.ZoomInterpSpeed = ZoomInterpSpeed;

	CameraManager.GroundPitch = GroundPitch;
	CameraManager.MapPitch = MapPitch;
	CameraManager.FlattenStartZoom = FlattenStartZoom;
	CameraManager.FlattenEndZoom = FlattenEndZoom;

	CameraManager.bUseOrthographicAtMapZoom = bUseOrthographicAtMapZoom;
	CameraManager.OrthographicEnterZoom = OrthographicEnterZoom;
	CameraManager.OrthographicExitZoom = OrthographicExitZoom;
	CameraManager.OrthographicFarClipPlane = OrthographicFarClipPlane;
	CameraManager.MapModeEnterZoom = MapModeEnterZoom;
	CameraManager.MapModeExitZoom = MapModeExitZoom;

	CameraManager.OrbitSpeed = OrbitSpeed;
	CameraManager.OrbitSmoothingTime = OrbitSmoothingTime;
	CameraManager.OrbitLeftKey = OrbitLeftKey;
	CameraManager.OrbitRightKey = OrbitRightKey;
}

#if WITH_EDITOR
void UCivSimCameraSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (!GEngine)
	{
		return;
	}

	// Push straight to any camera already playing, so the sliders can be judged live.
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		UWorld* World = Context.World();
		if (!World || !World->IsGameWorld())
		{
			continue;
		}

		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
		if (UCameraManagerComponent* CameraManager = Pawn ? Pawn->FindComponentByClass<UCameraManagerComponent>() : nullptr)
		{
			ApplyTo(*CameraManager);
			CameraManager->RefreshTuning();
		}
	}
}
#endif
