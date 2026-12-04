#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "PlayerInventoryWidget.generated.h"

class UInventoryComponent;
class UProgressBar;
class UResourceDefinition;
class USurvivalComponent;
class UTextBlock;
class UUniformGridPanel;

/** Full-screen slot grid of the resources in the player's inventory. */
UCLASS()
class CIVSIM_API UPlayerInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPlayerInventoryWidget(const FObjectInitializer& ObjectInitializer);

	void SetInventory(UInventoryComponent* InInventory);
	void SetStorageInventory(UInventoryComponent* InStorage);
	void DepositResource(UResourceDefinition* Resource);
	void WithdrawResource(UResourceDefinition* Resource);
	void ConsumeResource(UResourceDefinition* Resource);
	void Refresh();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UFUNCTION()
	void HandleInventoryChanged(UResourceDefinition* Resource, int32 PreviousQuantity, int32 NewQuantity);

	UFUNCTION()
	void HandleInventoryReset();

	UFUNCTION()
	void HandleSurvivalChanged();

	void UnbindInventory();
	void UnbindStorage();
	void RefreshStorage();
	void FillGrid(UUniformGridPanel* Grid, const TArray<struct FItemStack>& Stacks, bool bDepositOnClick);
	void BindSurvival();
	void UnbindSurvival();
	void RefreshSurvival();
	void SetGameplayInputBlocked(bool bBlocked);
	void CancelMovement();

	FTimerHandle MovementBlockHandle;
	bool bGameplayInputBlocked = false;
	uint64 OpenedOnFrame = 0;
	int32 GridBuildGeneration = 0;

	UPROPERTY()
	TObjectPtr<UInventoryComponent> Inventory;

	UPROPERTY()
	TObjectPtr<UInventoryComponent> StorageInventory;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> StorageColumn;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StoreHint;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StorageWeightText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> StorageWeightBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> StorageGrid;

	UPROPERTY()
	TObjectPtr<USurvivalComponent> Survival;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FoodText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WaterText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ComfortText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> FoodBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> WaterBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> ComfortBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WeightText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> WeightBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> SlotGrid;

	static constexpr int32 Columns = 6;
	static constexpr int32 MinimumSlots = 24;
	static constexpr float SlotSize = 72.f;
	static constexpr float SlotHeight = 104.f;
};

/** Slot button that moves its resource into or out of storage. */
UCLASS()
class CIVSIM_API UInventorySlotButton : public UButton
{
	GENERATED_BODY()

public:
	void Configure(UResourceDefinition* InResource, UPlayerInventoryWidget* InOwner, bool bInWithdraw = false);

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UResourceDefinition> Resource;

	UPROPERTY()
	TObjectPtr<UPlayerInventoryWidget> OwnerWidget;

	bool bWithdraw = false;
};

/** Small button under a consumable item icon. Uses one unit. */
UCLASS()
class CIVSIM_API UInventoryConsumeButton : public UButton
{
	GENERATED_BODY()

public:
	void Configure(UResourceDefinition* InResource, UPlayerInventoryWidget* InOwner);

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UResourceDefinition> Resource;

	UPROPERTY()
	TObjectPtr<UPlayerInventoryWidget> OwnerWidget;
};
