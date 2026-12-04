#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ResourceClickSubsystem.generated.h"

/**
 * Listens for a right click (interact). An output building drops resource
 * piles. A resource node is collected into the player pawn's inventory,
 * when that inventory has room.
 * Left click remains reserved for navigation / SetDestination.
 */
UCLASS()
class CIVSIM_API UResourceClickSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	void TryBindClick();

	UFUNCTION()
	void HandleInteractClick();

	/** True when the pawn is within InteractReach of Target. */
	bool IsInInteractReach(const AActor* Pawn, const AActor* Target) const;

	FTimerHandle BindRetryHandle;
	int32 BindAttempts = 0;
	uint64 LastHandledFrame = 0;
	bool bBound = false;

	static constexpr int32 MaxBindAttempts = 50;
	static constexpr float BindRetryInterval = 0.1f;

	/** Max distance (cm) from the player pawn to an interactable. */
	static constexpr float InteractReach = 250.f;
};
