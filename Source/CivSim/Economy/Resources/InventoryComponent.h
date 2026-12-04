#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ItemStack.h"
#include "InventoryComponent.generated.h"

class UResourceDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FInventoryChangedSignature,
	UResourceDefinition*, Resource,
	int32, PreviousQuantity,
	int32, NewQuantity);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInventoryResetSignature);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FInventoryCapacityChangedSignature,
	float, PreviousCapacity,
	float, NewCapacity);

/**
 * Weight-limited inventory used by players, villagers, buildings and stockpiles.
 *
 * AddResource and RemoveResource return the amount actually transferred.
 */
UCLASS(
	ClassGroup = (CivSim),
	meta = (BlueprintSpawnableComponent),
	DisplayName = "Inventory Component")
class CIVSIM_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	/**
	 * Attempts to add a resource.
	 * Returns the quantity accepted by this inventory.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	int32 AddResource(UResourceDefinition* Resource, int32 Quantity);

	/**
	 * Attempts to remove a resource.
	 * Returns the quantity actually removed.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	int32 RemoveResource(UResourceDefinition* Resource, int32 Quantity);

	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	void ClearInventory();

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	int32 GetResourceQuantity(const UResourceDefinition* Resource) const;

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	bool HasResource(
		const UResourceDefinition* Resource,
		int32 RequiredQuantity = 1) const;

	/** Returns how many units could currently be added. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	int32 GetAddableQuantity(
		const UResourceDefinition* Resource,
		int32 RequestedQuantity) const;

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	float GetCurrentWeight() const;

	/**
	 * Returns remaining weight.
	 * Returns -1 when this inventory has unlimited capacity.
	 */
	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	float GetRemainingWeight() const;

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	TArray<FItemStack> GetStacks() const;

	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	void SetMaxWeight(float NewMaxWeight);

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	float GetMaxWeight() const { return MaxWeight; }

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Inventory")
	FInventoryChangedSignature OnInventoryChanged;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Inventory")
	FInventoryResetSignature OnInventoryReset;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Inventory")
	FInventoryCapacityChangedSignature OnCapacityChanged;

protected:
	/**
	 * Maximum carried weight.
	 * Set to zero for unlimited capacity, suitable for some stockpiles.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Inventory",
		meta = (ClampMin = "0.0"))
	float MaxWeight = 50.f;

	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = "CivSim|Inventory",
		meta = (AllowPrivateAccess = "true"))
	TArray<FItemStack> Stacks;
	
	
public:
	/**
 * Returns the current inventory with one combined entry per resource.
 * Intended for UI and Blueprint use.
 */
	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	TArray<FItemStack> GetCurrentInventoryData() const;
};