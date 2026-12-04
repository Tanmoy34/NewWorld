#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutputBuilding.generated.h"

class UResourceDefinition;
class UStaticMeshComponent;

/**
 * World building the player extracts. Right-click drops resource piles.
 * Piles Per Extract is how many piles one click drops. Change it on the Blueprint or the placed actor.
 * A tree hides after its stock is gone and comes back later. A mine stays in the world.
 * Collecting those piles is separate.
 */
UCLASS(Abstract, DisplayName = "Output Building")
class CIVSIM_API AOutputBuilding : public AActor
{
	GENERATED_BODY()

public:
	AOutputBuilding();

	/** Drops the building's stock as resource piles. Returns how many were spawned. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Output Building")
	int32 Extract();

	/** True when this building cannot drop another pile right now. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Output Building")
	bool IsExtracted() const { return bIsCutDown || RemainingStock <= 0; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Output Building")
	UResourceDefinition* GetResource() const { return Resource; }

protected:
	virtual void BeginPlay() override;

	/** Resource piled on the ground. Assign DA_Wood, DA_IronOre, or DA_Coal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building")
	TObjectPtr<UResourceDefinition> Resource;

	/** Stock. Each click spends Piles Per Extract piles of Units Per Node, until this is gone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building",
		meta = (ClampMin = "1"))
	int32 TotalAmount = 30;

	/** Units held by each spawned pile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building",
		meta = (ClampMin = "1"))
	int32 UnitsPerNode = 10;

	/** How many piles one click drops. Set this on the Blueprint or the actor in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building",
		meta = (ClampMin = "1"))
	int32 PilesPerExtract = 3;

	/** When true, the building hides after its stock is gone. A mine leaves this off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building")
	bool bHideAfterExtract = false;

	/** When true, the building comes back after it has been cut down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building|Regrow")
	bool bCanRegrow = false;

	/** Seconds after extraction before the building comes back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building|Regrow",
		meta = (ClampMin = "0.0", EditCondition = "bCanRegrow"))
	float RegrowDelay = 60.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Output Building")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

private:
	FVector GetPileLocation(int32 PileIndex) const;
	void SetExtractedVisual(bool bExtracted);
	void Regrow();

	int32 RemainingStock = 0;
	int32 NextPileIndex = 0;
	bool bIsCutDown = false;
	FTimerHandle RegrowTimerHandle;
};
