// Fill out your copyright notice in the Description page of Project Settings.

#include "InteractionComponent.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	SetComponentTickEnabled(bInteractionEnabled);
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bInteractionEnabled)
	{
		return;
	}

	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || !PlayerController->WasInputKeyJustPressed(InteractKey))
	{
		return;
	}

	TryInteract();
}

bool UInteractionComponent::TryInteract()
{
	FHitResult Hit;
	if (!TraceForActor(Hit))
	{
		return false;
	}

	AActor* HitActor = Hit.GetActor();
	if (!IsValidTarget(HitActor, Hit.ImpactPoint))
	{
		return false;
	}

	LastInteractedActor = HitActor;
	OnActorInteracted.Broadcast(HitActor, HitActor->GetActorNameOrLabel(), Hit.ImpactPoint);
	return true;
}

void UInteractionComponent::SetInteractionEnabled(bool bEnabled)
{
	bInteractionEnabled = bEnabled;
	SetComponentTickEnabled(bEnabled);
}

bool UInteractionComponent::TraceForActor(FHitResult& OutHit) const
{
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController)
	{
		return false;
	}

	const bool bHit = PlayerController->ShouldShowMouseCursor()
		? TraceUnderCursor(*PlayerController, OutHit)
		: TraceFromCamera(*PlayerController, OutHit);

#if ENABLE_DRAW_DEBUG
	if (bDebugDrawTrace)
	{
		DrawDebugLine(GetWorld(), OutHit.TraceStart, bHit ? OutHit.ImpactPoint : OutHit.TraceEnd, FColor::Yellow, false, 2.f, 0, 1.f);
		if (bHit)
		{
			DrawDebugPoint(GetWorld(), OutHit.ImpactPoint, 12.f, FColor::Green, false, 2.f);
		}
	}
#endif

	return bHit;
}

bool UInteractionComponent::TraceUnderCursor(APlayerController& PlayerController, FHitResult& OutHit) const
{
	return PlayerController.GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(TraceChannel), /*bTraceComplex=*/false, OutHit);
}

bool UInteractionComponent::TraceFromCamera(APlayerController& PlayerController, FHitResult& OutHit) const
{
	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController.GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * TraceDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CivSimInteraction), /*bTraceComplex=*/false);
	Params.AddIgnoredActor(GetOwner());

	return GetWorld()->LineTraceSingleByChannel(OutHit, ViewLocation, TraceEnd, TraceChannel, Params);
}

bool UInteractionComponent::IsValidTarget(const AActor* Actor, const FVector& HitLocation) const
{
	if (!Actor || Actor == GetOwner())
	{
		return false;
	}

	if (!RequiredActorTags.IsEmpty())
	{
		const bool bTagged = RequiredActorTags.ContainsByPredicate([Actor](const FName& Tag) { return Actor->ActorHasTag(Tag); });
		if (!bTagged)
		{
			return false;
		}
	}

	if (MaxInteractRange > 0.f && GetOwner())
	{
		if (FVector::Dist(GetOwner()->GetActorLocation(), HitLocation) > MaxInteractRange)
		{
			return false;
		}
	}

	return true;
}

APlayerController* UInteractionComponent::GetOwningPlayerController() const
{
	if (const APawn* OwningPawn = Cast<APawn>(GetOwner()))
	{
		return Cast<APlayerController>(OwningPawn->GetController());
	}

	return GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
}
