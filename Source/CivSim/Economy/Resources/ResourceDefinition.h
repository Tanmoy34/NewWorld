#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ResourceDefinition.generated.h"

class UStaticMesh;
class UTexture2D;

/**
 * Immutable data describing one resource type.
 *
 * Create Blueprint/Data Asset instances for Wood, Stone, Food, etc.
 * Runtime quantities belong in UInventoryComponent, not here.
 */
UCLASS(BlueprintType, DisplayName = "Resource Definition")
class CIVSIM_API UResourceDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Stable identifier such as Wood, Stone or IronOre. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resource")
	FName ResourceId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resource")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resource")
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resource|Visuals")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resource|Visuals")
	TSoftObjectPtr<UStaticMesh> WorldMesh;

	/** Maximum quantity represented by one inventory stack. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resource|Inventory",
		meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStackSize = 50;

	/** Weight of one unit. Zero means weightless. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resource|Inventory",
		meta = (ClampMin = "0.0"))
	float UnitWeight = 1.f;
};