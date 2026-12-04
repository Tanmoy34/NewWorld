#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PlayerInventorySubsystem.generated.h"

class UInventoryComponent;
class UPlayerInventoryWidget;

/** Toggles the player inventory panel from the AI_Player_inventory input action. */
UCLASS()
class CIVSIM_API UPlayerInventorySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Opens the inventory screen with a storage box beside the player grid. */
	void OpenStorage(UInventoryComponent* StorageInventory);

	/** Ignores the inventory key for the rest of this frame so a close does not immediately reopen. */
	void SuppressToggleThisFrame();

private:
	void TryBindToggle();

	void HandleToggle();

	void ShowInventory(class APlayerController* PlayerController, UInventoryComponent* StorageInventory);

	TSubclassOf<UPlayerInventoryWidget> ResolveWidgetClass() const;

	UPROPERTY()
	TObjectPtr<UPlayerInventoryWidget> InventoryWidget;

	FTimerHandle BindRetryHandle;
	int32 BindAttempts = 0;
	uint64 SuppressedToggleFrame = 0;
	bool bBound = false;

	static constexpr int32 MaxBindAttempts = 50;
	static constexpr float BindRetryInterval = 0.1f;
};
