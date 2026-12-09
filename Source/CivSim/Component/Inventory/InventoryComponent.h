#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryItemStack.h"
#include "InventoryComponent.generated.h"

class UDataAsset;
class AActor;
class UInputAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FInventoryChangedSignature,
	UDataAsset*, Resource,
	int32, PreviousQuantity,
	int32, NewQuantity);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInventoryResetSignature);

/** Fires when Tab (AI_Player_inventory_open) opens or closes the inventory screen. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInventoryOpenChangedSignature, bool, bIsOpen);

/**
 * Stackable inventory for the player.
 *
 * Typical pickup flow (Blueprint):
 *   Interact hits Resorce_actor → Add From Resource Actor (that actor)
 *   → destroys the world actor if anything was added.
 *
 * Reads the actor's Item variable (DA_ResourceDefinition / S_ItemStack).
 */
UCLASS(ClassGroup = (CivSim), meta = (BlueprintSpawnableComponent), DisplayName = "Inventory Component")
class CIVSIM_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	/**
	 * Pickup helper for your Resorce_actor / R_Wood / R_Fruit actors.
	 * Reads Item (and Quantity if present) from the actor, stacks it, then
	 * destroys the actor when something was added.
	 * Returns how many units were added.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	int32 AddFromResourceActor(AActor* ResourceActor);

	/**
	 * Same as AddFromResourceActor, but you choose the amount.
	 * Use when the actor only has the DA and you want a specific quantity.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	int32 AddFromResourceActorAmount(AActor* ResourceActor, int32 Quantity);

	/** Low-level add. Prefer AddFromResourceActor when picking up world nodes. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	int32 AddItem(UDataAsset* Resource, int32 Quantity = 1);

	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	int32 RemoveItem(UDataAsset* Resource, int32 Quantity = 1);

	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	void ClearInventory();

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	int32 GetItemQuantity(const UDataAsset* Resource) const;

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	bool HasItem(const UDataAsset* Resource, int32 Quantity = 1) const;

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory")
	TArray<FInventoryItemStack> GetItems() const;

	/**
	 * Use this instead of Break Inventory Item Stack.
	 * Set Resource Class to DA_ResourceDefinition. The Resource output pin
	 * then becomes that type, so it can go straight into Setup Slot.
	 * Break shows "Data Asset" because C++ cannot store a Blueprint-only class.
	 */
	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory", meta = (DeterminesOutputType = "ResourceClass"))
	UObject* GetTypedStackResource(
		const FInventoryItemStack& Stack,
		TSubclassOf<UDataAsset> ResourceClass,
		int32& Quantity) const;

	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory")
	void DebugPrintInventory() const;

	// --- Inventory screen (Tab) -------------------------------------------------
	//
	// Bind On Inventory Open Changed in the character Event Graph: true means
	// create and show WBP_PlayerScreen, false means remove it. While open the pawn
	// cannot move; the same key closes it and restores movement. Closing from a
	// button should call Set Inventory Open (false) so the lock is released too.

	/** True when the screen just opened, false when it just closed. */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Inventory Screen")
	FInventoryOpenChangedSignature OnInventoryOpenChanged;

	/** Opens or closes the inventory. Does nothing when already in that state. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory Screen")
	void SetInventoryOpen(bool bOpen);

	/** Opens the inventory when closed, and closes it when open. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Inventory Screen")
	void ToggleInventory();

	UFUNCTION(BlueprintPure, Category = "CivSim|Inventory Screen")
	bool IsInventoryOpen() const { return bInventoryOpen; }

	/**
	 * Action mapped to Tab in IMC_Default. Left empty, the component loads
	 * AI_Player_inventory_open from Content/TopDown/MY_staff/INput.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Inventory Screen")
	TObjectPtr<UInputAction> OpenAction;

	/** Soft cap per stack row. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Inventory", meta = (ClampMin = "0"))
	int32 MaxStackSize = 0;

	/** Destroy the resource actor after a successful AddFromResourceActor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Inventory")
	bool bDestroyActorOnPickup = true;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Inventory")
	FInventoryChangedSignature OnInventoryChanged;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Inventory")
	FInventoryResetSignature OnInventoryReset;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Live contents. Use Get Items in Blueprint, or call Debug Print Inventory. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Inventory")
	TArray<FInventoryItemStack> Items;

private:
	/** Pulls DA + quantity from Resorce_actor's Item / Quantity fields. */
	bool TryReadResourceFromActor(AActor* ResourceActor, UDataAsset*& OutResource, int32& OutQuantity) const;

	/** When Item is None, find DA_ResourceDefinition asset named like the actor (R_Wood → R_Wood). */
	UDataAsset* FindResourceDAByActorName(const AActor* ResourceActor) const;

	int32 ResolveMaxStack(const UDataAsset* Resource) const;

	// --- Inventory screen (Tab) internals ---
	bool TryBindOpenAction();
	void HandleOpenAction();
	void ApplyMovementLock();
	void ReleaseMovementLock();

	bool bInventoryOpen = false;
	bool bOpenActionBound = false;
	bool bMoveInputIgnored = false;
	bool bWalkSpeedSaved = false;
	float SavedMaxWalkSpeed = 0.f;

	int32 BindAttempts = 0;
	FTimerHandle BindRetryHandle;
};
