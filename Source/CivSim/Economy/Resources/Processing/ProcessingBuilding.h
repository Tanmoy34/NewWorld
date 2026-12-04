#pragma once

#include "CoreMinimal.h"
#include "Economy/Resources/Storage/Storage.h"
#include "ProcessingRecipe.h"
#include "ProcessingBuilding.generated.h"

class UResourceDefinition;

/**
 * Storage that turns one resource into another after a delay.
 * The player deposits and withdraws through the same inventory.
 * Place this class, then make a Blueprint child for the mesh and recipe.
 */
UCLASS(DisplayName = "Processing Building")
class CIVSIM_API AProcessingBuilding : public AStorage
{
	GENERATED_BODY()

public:
	AProcessingBuilding();

	UFUNCTION(BlueprintPure, Category = "CivSim|Processing")
	bool IsProcessing() const { return bIsProcessing; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Processing")
	UProcessingRecipe* GetRecipe() const { return Recipe; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Processing")
	TObjectPtr<UProcessingRecipe> Recipe;

	/** True only while the process timer is running. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Processing")
	bool bIsProcessing = false;

private:
	void TryStartJob();
	void FinishJob();
	void DeliverPendingOutput();

	UFUNCTION()
	void HandleInventoryChanged(
		UResourceDefinition* Resource,
		int32 PreviousQuantity,
		int32 NewQuantity);

	bool OutputFitsAfterRemovingInput(
		const UResourceDefinition* InputResource,
		int32 InputAmount,
		const UResourceDefinition* OutputResource,
		int32 OutputAmount) const;

	/** Output of the running job, captured when the input is removed. */
	UPROPERTY()
	TObjectPtr<UResourceDefinition> JobOutputResource;

	/** Units already paid for that did not fit when the job finished. */
	UPROPERTY()
	TObjectPtr<UResourceDefinition> PendingOutputResource;

	int32 JobOutputAmount = 0;
	int32 PendingOutput = 0;

	FTimerHandle ProcessTimerHandle;

	/** Stops an inventory broadcast from starting a second job mid-update. */
	bool bBlockJobStart = false;
};
