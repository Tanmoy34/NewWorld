#pragma once

#include "CoreMinimal.h"
#include "InventoryItemStack.generated.h"

class UDataAsset;

/**
 * One row in an inventory: a resource data asset + how many.
 * Pass your DA_ResourceDefinition assets (or any Data Asset) as Resource.
 */
USTRUCT(BlueprintType)
struct CIVSIM_API FInventoryItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Inventory")
	TObjectPtr<UDataAsset> Resource = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Inventory", meta = (ClampMin = "0"))
	int32 Quantity = 0;

	FInventoryItemStack() = default;

	FInventoryItemStack(UDataAsset* InResource, int32 InQuantity)
		: Resource(InResource)
		, Quantity(FMath::Max(0, InQuantity))
	{
	}

	bool IsEmpty() const
	{
		return Resource == nullptr || Quantity <= 0;
	}
};
