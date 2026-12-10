#pragma once

#include "CoreMinimal.h"
#include "Component/Inventory/InventoryComponent.h"
#include "StorageComponent.generated.h"

class APawn;

/** Fires when the storage screen should be created (true) or removed (false). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FStorageOpenChangedSignature, bool, bIsOpen, APawn*, User);

/**
 * Chest / container inventory. Same stacking rules as the player inventory, but it has
 * no Tab key of its own: the interact hit calls Open For, and closing releases the pawn.
 *
 * Typical flow (Blueprint):
 *   Interact on the chest -> Open For (player pawn)
 *   -> On Storage Open Changed creates WBP_StorageScreen with both components
 *   -> slot clicks call Transfer Stack To on one component with the other as Target.
 */
UCLASS(ClassGroup = (CivSim), meta = (BlueprintSpawnableComponent), DisplayName = "Storage Component")
class CIVSIM_API UStorageComponent : public UInventoryComponent
{
	GENERATED_BODY()

public:
	UStorageComponent();

	/** Opens this storage for a pawn and holds that pawn still until Close. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Storage")
	bool OpenFor(APawn* User);

	UFUNCTION(BlueprintCallable, Category = "CivSim|Storage")
	void Close();

	/** Opens for the pawn when closed, closes when already open for it. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Storage")
	bool ToggleFor(APawn* User);

	UFUNCTION(BlueprintPure, Category = "CivSim|Storage")
	bool IsStorageOpen() const { return CurrentUser.IsValid(); }

	/** The pawn that has this storage open, or None. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Storage")
	APawn* GetCurrentUser() const { return CurrentUser.Get(); }

	/** The inventory of the pawn that has this open. Pass it as Target on transfer nodes. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Storage")
	UInventoryComponent* GetUserInventory() const;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Storage")
	FStorageOpenChangedSignature OnStorageOpenChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TWeakObjectPtr<APawn> CurrentUser;
};
