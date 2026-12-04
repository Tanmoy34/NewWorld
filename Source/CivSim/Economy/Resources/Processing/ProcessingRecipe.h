#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "ProcessingRecipe.generated.h"

/**
 * Converts a quantity of one resource into a quantity of another.
 * Amounts live on the recipe. The resource assets stay quantity-free.
 */
UCLASS(BlueprintType, DisplayName = "Processing Recipe")
class CIVSIM_API UProcessingRecipe : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CivSim|Recipe")
	TObjectPtr<UResourceDefinition> InputResource;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CivSim|Recipe",
		meta = (ClampMin = "1"))
	int32 InputAmount = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CivSim|Recipe")
	TObjectPtr<UResourceDefinition> OutputResource;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CivSim|Recipe",
		meta = (ClampMin = "1"))
	int32 OutputAmount = 1;

	/** Delay after the input is taken before the output is added. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CivSim|Recipe",
		meta = (ClampMin = "0.1"))
	float ProcessSeconds = 5.f;
};
