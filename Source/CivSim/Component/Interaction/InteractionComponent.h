// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
#include "InteractionComponent.generated.h"

class UCameraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FCivSimActorInteracted, AActor*, InteractedActor, const FString&, ActorName, FVector, HitLocation);

/**
 * Turns a right mouse click into "the player interacted with this actor".
 *
 * The click is resolved against whatever the cursor is over when the mouse cursor is
 * shown, and against the centre of the camera otherwise, so the same component works in
 * map view and in third person. Nothing happens to the actor itself - the component only
 * reports the hit, and the character Blueprint decides what interacting means.
 *
 * Add it to the player character and bind OnActorInteracted in the event graph.
 */
UCLASS(ClassGroup = (CivSim), meta = (BlueprintSpawnableComponent), DisplayName = "Interaction Component")
class CIVSIM_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	/**
	 * Fires when a right click lands on an actor. ActorName is the actor's label in the
	 * editor and its object name in a packaged build.
	 */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Interaction")
	FCivSimActorInteracted OnActorInteracted;

	/** Runs the interaction trace right now, as if the player had right clicked. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Interaction")
	bool TryInteract();

	/** Last actor the player right clicked, or null if there has not been one. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Interaction")
	AActor* GetLastInteractedActor() const { return LastInteractedActor; }

	/** Stops and starts the right-click watch without removing the component. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Interaction")
	void SetInteractionEnabled(bool bEnabled);

	/** The button that interacts. Right mouse by default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Interaction")
	FKey InteractKey = EKeys::RightMouseButton;

	/** How far from the camera the interaction trace reaches, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Interaction", meta = (ClampMin = "100.0"))
	float TraceDistance = 100000.f;

	/**
	 * Furthest the actor may be from the character and still count, in cm. 0 removes the
	 * limit, which is what map view wants.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Interaction", meta = (ClampMin = "0.0"))
	float MaxInteractRange = 0.f;

	/** Trace channel the interaction uses. Visibility hits anything the player can see. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Interaction")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	/** Only actors with one of these tags can be interacted with. Empty allows every actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Interaction")
	TArray<FName> RequiredActorTags;

	/** Draws the interaction trace and the hit point for a moment. Editor builds only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Interaction")
	bool bDebugDrawTrace = false;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Resolves the click into a world hit, under the cursor when there is one. */
	bool TraceForActor(FHitResult& OutHit) const;

	bool TraceUnderCursor(APlayerController& PlayerController, FHitResult& OutHit) const;
	bool TraceFromCamera(APlayerController& PlayerController, FHitResult& OutHit) const;

	/** Tag and range filtering, so the delegate only ever sees valid targets. */
	bool IsValidTarget(const AActor* Actor, const FVector& HitLocation) const;

	APlayerController* GetOwningPlayerController() const;

	UPROPERTY(Transient)
	TObjectPtr<AActor> LastInteractedActor;

	bool bInteractionEnabled = true;
};
