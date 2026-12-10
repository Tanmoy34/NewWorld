#include "Component/Inventory/StorageComponent.h"

#include "GameFramework/Pawn.h"

UStorageComponent::UStorageComponent()
{
	// A chest holds a fixed number of rows; raise it per chest in the Details panel.
	MaxSlots = 20;
	// The chest is the destination of a pickup, never the thing being picked up.
	bDestroyActorOnPickup = false;
}

void UStorageComponent::BeginPlay()
{
	// Deliberately skips UInventoryComponent::BeginPlay: a chest must not bind the Tab
	// action, even when it lives on a pawn such as a pack animal.
	UActorComponent::BeginPlay();
}

void UStorageComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Close();
	Super::EndPlay(EndPlayReason);
}

UInventoryComponent* UStorageComponent::GetUserInventory() const
{
	APawn* User = CurrentUser.Get();
	return User ? User->FindComponentByClass<UInventoryComponent>() : nullptr;
}

bool UStorageComponent::OpenFor(APawn* User)
{
	if (!IsValid(User))
	{
		return false;
	}

	if (CurrentUser.Get() == User)
	{
		return true;
	}

	// One user at a time, so two pawns cannot move the same stack.
	if (CurrentUser.IsValid())
	{
		return false;
	}

	CurrentUser = User;

	if (UInventoryComponent* UserInventory = GetUserInventory())
	{
		UserInventory->SetMovementLocked(true);
	}

	OnStorageOpenChanged.Broadcast(true, User);
	return true;
}

void UStorageComponent::Close()
{
	if (!CurrentUser.IsValid())
	{
		return;
	}

	APawn* User = CurrentUser.Get();

	if (UInventoryComponent* UserInventory = GetUserInventory())
	{
		UserInventory->SetMovementLocked(false);
	}

	CurrentUser = nullptr;
	OnStorageOpenChanged.Broadcast(false, User);
}

bool UStorageComponent::ToggleFor(APawn* User)
{
	if (CurrentUser.Get() == User)
	{
		Close();
		return false;
	}

	return OpenFor(User);
}
