#include "InventoryComponent.h"

#include "ResourceDefinition.h"

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UInventoryComponent::AddResource(
	UResourceDefinition* Resource,
	int32 Quantity)
{
	if (!IsValid(Resource) || Quantity <= 0)
	{
		return 0;
	}

	const int32 QuantityToAdd = GetAddableQuantity(Resource, Quantity);
	if (QuantityToAdd <= 0)
	{
		return 0;
	}

	const int32 PreviousQuantity = GetResourceQuantity(Resource);
	const int32 StackLimit = FMath::Max(1, Resource->MaxStackSize);
	int32 RemainingQuantity = QuantityToAdd;

	// Fill existing partial stacks first.
	for (FItemStack& Stack : Stacks)
	{
		if (Stack.Resource != Resource || Stack.Quantity >= StackLimit)
		{
			continue;
		}

		const int32 AddedToStack = FMath::Min(
			StackLimit - Stack.Quantity,
			RemainingQuantity);

		Stack.Quantity += AddedToStack;
		RemainingQuantity -= AddedToStack;

		if (RemainingQuantity <= 0)
		{
			break;
		}
	}

	// Create additional stacks when necessary.
	while (RemainingQuantity > 0)
	{
		const int32 NewStackQuantity =
			FMath::Min(StackLimit, RemainingQuantity);

		Stacks.Emplace(Resource, NewStackQuantity);
		RemainingQuantity -= NewStackQuantity;
	}

	OnInventoryChanged.Broadcast(
		Resource,
		PreviousQuantity,
		PreviousQuantity + QuantityToAdd);

	return QuantityToAdd;
}

int32 UInventoryComponent::RemoveResource(
	UResourceDefinition* Resource,
	int32 Quantity)
{
	if (!IsValid(Resource) || Quantity <= 0)
	{
		return 0;
	}

	const int32 PreviousQuantity = GetResourceQuantity(Resource);
	int32 RemainingToRemove = FMath::Min(Quantity, PreviousQuantity);

	if (RemainingToRemove <= 0)
	{
		return 0;
	}

	const int32 QuantityToRemove = RemainingToRemove;

	// Remove from the last matching stack first.
	for (int32 Index = Stacks.Num() - 1;
			Index >= 0 && RemainingToRemove > 0;
			--Index)
	{
		FItemStack& Stack = Stacks[Index];

		if (Stack.Resource != Resource)
		{
			continue;
		}

		const int32 RemovedFromStack =
			FMath::Min(Stack.Quantity, RemainingToRemove);

		Stack.Quantity -= RemovedFromStack;
		RemainingToRemove -= RemovedFromStack;

		if (Stack.Quantity <= 0)
		{
			Stacks.RemoveAt(Index);
		}
	}

	OnInventoryChanged.Broadcast(
		Resource,
		PreviousQuantity,
		PreviousQuantity - QuantityToRemove);

	return QuantityToRemove;
}

void UInventoryComponent::ClearInventory()
{
	if (Stacks.IsEmpty())
	{
		return;
	}

	Stacks.Reset();
	OnInventoryReset.Broadcast();
}

int32 UInventoryComponent::GetResourceQuantity(
	const UResourceDefinition* Resource) const
{
	if (!IsValid(Resource))
	{
		return 0;
	}

	int32 TotalQuantity = 0;

	for (const FItemStack& Stack : Stacks)
	{
		if (Stack.Resource == Resource)
		{
			TotalQuantity += FMath::Max(0, Stack.Quantity);
		}
	}

	return TotalQuantity;
}

bool UInventoryComponent::HasResource(
	const UResourceDefinition* Resource,
	int32 RequiredQuantity) const
{
	return RequiredQuantity <= 0 ||
		GetResourceQuantity(Resource) >= RequiredQuantity;
}

int32 UInventoryComponent::GetAddableQuantity(
	const UResourceDefinition* Resource,
	int32 RequestedQuantity) const
{
	if (!IsValid(Resource) || RequestedQuantity <= 0)
	{
		return 0;
	}

	// Zero capacity or zero unit weight means this resource is unrestricted.
	if (MaxWeight <= 0.f ||
		Resource->UnitWeight <= KINDA_SMALL_NUMBER)
	{
		return RequestedQuantity;
	}

	const float RemainingWeight =
		FMath::Max(0.f, MaxWeight - GetCurrentWeight());

	const int32 QuantityByWeight = FMath::FloorToInt(
		(RemainingWeight + KINDA_SMALL_NUMBER) /
		Resource->UnitWeight);

	return FMath::Clamp(
		QuantityByWeight,
		0,
		RequestedQuantity);
}

float UInventoryComponent::GetCurrentWeight() const
{
	float TotalWeight = 0.f;

	for (const FItemStack& Stack : Stacks)
	{
		if (IsValid(Stack.Resource) && Stack.Quantity > 0)
		{
			TotalWeight +=
				Stack.Resource->UnitWeight * Stack.Quantity;
		}
	}

	return TotalWeight;
}

float UInventoryComponent::GetRemainingWeight() const
{
	if (MaxWeight <= 0.f)
	{
		return -1.f;
	}

	return FMath::Max(0.f, MaxWeight - GetCurrentWeight());
}

TArray<FItemStack> UInventoryComponent::GetStacks() const
{
	return Stacks;
}

void UInventoryComponent::SetMaxWeight(float NewMaxWeight)
{
	const float ClampedWeight = FMath::Max(0.f, NewMaxWeight);

	if (FMath::IsNearlyEqual(MaxWeight, ClampedWeight))
	{
		return;
	}

	const float PreviousCapacity = MaxWeight;
	MaxWeight = ClampedWeight;

	// Reducing capacity does not silently delete existing resources.
	OnCapacityChanged.Broadcast(PreviousCapacity, MaxWeight);
}

TArray<FItemStack> UInventoryComponent::GetCurrentInventoryData() const
{
	TArray<FItemStack> InventoryData;
	for (const FItemStack& Stack : Stacks)
	{
		if (!IsValid(Stack.Resource) || Stack.Quantity <= 0)
		{
			continue;
		}
		FItemStack* ExistingEntry = InventoryData.FindByPredicate(
			[&Stack](const FItemStack& Entry)
			{
				return Entry.Resource == Stack.Resource;
			});
		if (ExistingEntry)
		{
			ExistingEntry->Quantity += Stack.Quantity;
		}
		else
		{
			InventoryData.Add(
				FItemStack(Stack.Resource, Stack.Quantity));
		}
	}
	return InventoryData;
}
