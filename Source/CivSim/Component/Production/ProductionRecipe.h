#pragma once

#include "CoreMinimal.h"
#include "Component/Inventory/InventoryItemStack.h"
#include "Engine/DataAsset.h"
#include "ProductionRecipe.generated.h"

class UTexture2D;

/**
 * One data-driven crafting recipe for a production building.
 *
 * Examples:
 *   1x Wood -> 2x Plank in 3.0s                      (single input, single output)
 *   2x Iron Ore + 1x Coal -> 1x Iron Ingot in 5.0s   (multi input)
 *   1x Iron Ingot -> 2x Plate + 4x Screw in 4.0s     (multi output)
 *
 * Create one asset per recipe (Miscellaneous -> Data Asset -> Production Recipe) and
 * list it in the Available Recipes array of a Production Component.
 */
UCLASS(BlueprintType, DisplayName = "Production Recipe")
class CIVSIM_API UProductionRecipe : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Optional stable identifier for save/load or lookups. Falls back to the asset name when None. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Production")
	FName RecipeId;

	/** Player-facing recipe title shown in the building UI, e.g. "Saw Planks". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Production")
	FText DisplayName;

	/** Optional tooltip / inspector description explaining what this recipe does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Production", meta = (MultiLine = "true"))
	FText Description;

	/** Icon displayed in recipe pickers and building inspectors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Production")
	TObjectPtr<UTexture2D> Icon = nullptr;

	/** Raw resources and quantities consumed at the start of one craft cycle. Supports one or many items. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Production")
	TArray<FInventoryItemStack> Inputs;

	/** Finished resources and quantities produced when one craft cycle completes. Supports one or many items. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Production")
	TArray<FInventoryItemStack> Outputs;

	/** Base time in seconds to complete one cycle at 1x production speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Production", meta = (ClampMin = "0.1", Units = "s"))
	float CraftDuration = 5.0f;

	/** Returns Recipe Id when set, otherwise the asset's own name. Use this as the save/lookup key. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	FName GetEffectiveRecipeId() const;

	/** True when Craft Duration is positive and there is at least one valid input and one valid output. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	bool IsRecipeValid() const;

	/** Inputs with null/zero rows stripped and duplicate resources merged into a single summed row. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	TArray<FInventoryItemStack> GetValidInputs() const;

	/** Outputs with null/zero rows stripped and duplicate resources merged into a single summed row. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	TArray<FInventoryItemStack> GetValidOutputs() const;

	/** True when Resource is one of the ingredients consumed by this recipe. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	bool UsesInputResource(const UDataAsset* Resource) const;

	/** True when Resource is one of the products created by this recipe. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	bool ProducesOutputResource(const UDataAsset* Resource) const;

	/** Total units of Resource consumed per craft cycle, or 0 when this recipe does not use it. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	int32 GetRequiredInputQuantity(const UDataAsset* Resource) const;

	/** Total units of Resource produced per craft cycle, or 0 when this recipe does not produce it. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	int32 GetOutputQuantity(const UDataAsset* Resource) const;

	/**
	 * Use this instead of Break Inventory Item Stack on recipe rows.
	 * Set Resource Class to DA_ResourceDefinition and the Resource output pin becomes
	 * that type, so a widget can read icon/name without a Cast node.
	 * Mirrors Inventory Component -> Get Typed Stack Resource.
	 */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production", meta = (DeterminesOutputType = "ResourceClass"))
	static UObject* GetTypedStackResource(
		const FInventoryItemStack& Stack,
		TSubclassOf<UDataAsset> ResourceClass,
		int32& Quantity);

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
