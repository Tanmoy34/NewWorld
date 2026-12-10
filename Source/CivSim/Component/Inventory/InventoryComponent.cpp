#include "Component/Inventory/InventoryComponent.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "CivSim.h"
#include "Engine/DataAsset.h"
#include "Engine/Engine.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "TimerManager.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Possession can land after BeginPlay, so auto-binding retries for a short while. */
	constexpr int32 MaxInventoryBindAttempts = 20;
	constexpr float InventoryBindRetryInterval = 0.1f;
}

namespace InventoryComponentPrivate
{
	void ScreenMsg(const FString& Message, const FColor& Color = FColor::Yellow)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 4.f, Color, Message);
		}
	}

	bool ReadIntProperty(const void* Container, const FProperty* Property, int32& OutValue)
	{
		if (const FIntProperty* IntProp = CastField<FIntProperty>(Property))
		{
			OutValue = IntProp->GetPropertyValue_InContainer(Container);
			return true;
		}
		return false;
	}

	UDataAsset* ReadDataAssetProperty(const void* Container, FProperty* Property)
	{
		if (!Property || !Container)
		{
			return nullptr;
		}

		if (const FObjectPropertyBase* ObjectProp = CastField<FObjectPropertyBase>(Property))
		{
			return Cast<UDataAsset>(ObjectProp->GetObjectPropertyValue_InContainer(Container));
		}

		if (const FSoftObjectProperty* SoftProp = CastField<FSoftObjectProperty>(Property))
		{
			const FSoftObjectPtr SoftValue = SoftProp->GetPropertyValue_InContainer(Container);
			return Cast<UDataAsset>(SoftValue.LoadSynchronous());
		}

		return nullptr;
	}

	bool ReadItemStruct(
		const void* StructPtr,
		UScriptStruct* Struct,
		UDataAsset*& OutResource,
		int32& OutQuantity)
	{
		if (!StructPtr || !Struct)
		{
			return false;
		}

		static const FName ResourceNames[] = {
			TEXT("Resource"),
			TEXT("Item"),
			TEXT("ResourceDefinition"),
			TEXT("DA"),
		};

		for (const FName& Name : ResourceNames)
		{
			if (FProperty* Field = Struct->FindPropertyByName(Name))
			{
				if (UDataAsset* Found = ReadDataAssetProperty(StructPtr, Field))
				{
					OutResource = Found;
					break;
				}
			}
		}

		static const FName QuantityNames[] = {
			TEXT("Quantity"),
			TEXT("Amount"),
			TEXT("Count"),
		};

		for (const FName& Name : QuantityNames)
		{
			if (FProperty* Field = Struct->FindPropertyByName(Name))
			{
				if (ReadIntProperty(StructPtr, Field, OutQuantity))
				{
					break;
				}
			}
		}

		return IsValid(OutResource);
	}
}

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	// Click-to-move writes a requested velocity during input, before movement simulates.
	// Ticking first lets the lock clear that request on the same frame.
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	// Only a player pawn drives the Tab screen. On storage or other owners this is a no-op.
	if (!Cast<APawn>(GetOwner()))
	{
		return;
	}

	if (!OpenAction)
	{
		OpenAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/TopDown/MY_staff/INput/AI_Player_inventory_open.AI_Player_inventory_open"));
	}

	if (!OpenAction)
	{
		UE_LOG(LogCivSim, Warning,
			TEXT("InventoryComponent on %s has no Open Action. Assign AI_Player_inventory_open on the component."),
			*GetNameSafe(GetOwner()));
		return;
	}

	if (!TryBindOpenAction())
	{
		GetWorld()->GetTimerManager().SetTimer(
			BindRetryHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (TryBindOpenAction() || ++BindAttempts >= MaxInventoryBindAttempts)
				{
					GetWorld()->GetTimerManager().ClearTimer(BindRetryHandle);
					if (!bOpenActionBound)
					{
						UE_LOG(LogCivSim, Warning,
							TEXT("InventoryComponent on %s could not bind AI_Player_inventory_open. Add the component to the possessed pawn."),
							*GetNameSafe(GetOwner()));
					}
				}
			}),
			InventoryBindRetryInterval,
			true);
	}
}

void UInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BindRetryHandle);
	}

	if (bInventoryOpen || bExternalMovementLock)
	{
		ReleaseMovementLock();
		bInventoryOpen = false;
		bExternalMovementLock = false;
	}

	Super::EndPlay(EndPlayReason);
}

void UInventoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bInventoryOpen || bExternalMovementLock)
	{
		ApplyMovementLock();
	}
}

void UInventoryComponent::SetInventoryOpen(bool bOpen)
{
	if (bInventoryOpen == bOpen)
	{
		return;
	}

	bInventoryOpen = bOpen;
	if (bInventoryOpen)
	{
		ApplyMovementLock();
		SetComponentTickEnabled(true);
	}
	else if (!bExternalMovementLock)
	{
		SetComponentTickEnabled(false);
		ReleaseMovementLock();
	}

	OnInventoryOpenChanged.Broadcast(bInventoryOpen);
}

void UInventoryComponent::SetMovementLocked(bool bLocked)
{
	if (bExternalMovementLock == bLocked)
	{
		return;
	}

	bExternalMovementLock = bLocked;
	if (bExternalMovementLock)
	{
		ApplyMovementLock();
		SetComponentTickEnabled(true);
	}
	else if (!bInventoryOpen)
	{
		SetComponentTickEnabled(false);
		ReleaseMovementLock();
	}
}

void UInventoryComponent::ToggleInventory()
{
	SetInventoryOpen(!bInventoryOpen);
}

bool UInventoryComponent::TryBindOpenAction()
{
	if (bOpenActionBound)
	{
		return true;
	}

	APawn* OwningPawn = Cast<APawn>(GetOwner());
	if (!OwningPawn || !OpenAction)
	{
		return false;
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(OwningPawn->InputComponent);
	if (!EnhancedInput)
	{
		if (const APlayerController* Controller = Cast<APlayerController>(OwningPawn->GetController()))
		{
			EnhancedInput = Cast<UEnhancedInputComponent>(Controller->InputComponent);
		}
	}

	if (!EnhancedInput)
	{
		return false;
	}

	// Started fires once per press. The action has no triggers of its own, so Triggered
	// would repeat for the whole time Tab is held and open and close on the same press.
	EnhancedInput->BindActionValueLambda(OpenAction, ETriggerEvent::Started,
		[this](const FInputActionValue&)
		{
			HandleOpenAction();
		});
	bOpenActionBound = true;
	return true;
}

void UInventoryComponent::HandleOpenAction()
{
	ToggleInventory();
}

void UInventoryComponent::ApplyMovementLock()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return;
	}

	if (AController* Controller = Pawn->GetController())
	{
		// Drops a click-to-move path so it cannot resume the moment the screen closes.
		Controller->StopMovement();

		if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
		{
			if (!bMoveInputIgnored)
			{
				PlayerController->SetIgnoreMoveInput(true);
				bMoveInputIgnored = true;
			}
		}
	}

	if (UCharacterMovementComponent* Movement = Pawn->FindComponentByClass<UCharacterMovementComponent>())
	{
		if (!bWalkSpeedSaved)
		{
			SavedMaxWalkSpeed = Movement->MaxWalkSpeed;
			bWalkSpeedSaved = true;
		}

		// Path following applies its requested velocity through MaxWalkSpeed, so 0 holds
		// the pawn even when a destination click arrives while the screen is open.
		Movement->MaxWalkSpeed = 0.f;
		Movement->StopMovementImmediately();
		Movement->Velocity = FVector::ZeroVector;
	}
}

void UInventoryComponent::ReleaseMovementLock()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		bMoveInputIgnored = false;
		bWalkSpeedSaved = false;
		return;
	}

	if (AController* Controller = Pawn->GetController())
	{
		Controller->StopMovement();

		if (bMoveInputIgnored)
		{
			if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
			{
				PlayerController->SetIgnoreMoveInput(false);
			}
			bMoveInputIgnored = false;
		}
	}

	if (UCharacterMovementComponent* Movement = Pawn->FindComponentByClass<UCharacterMovementComponent>())
	{
		if (bWalkSpeedSaved)
		{
			Movement->MaxWalkSpeed = SavedMaxWalkSpeed;
			bWalkSpeedSaved = false;
		}
		Movement->StopMovementImmediately();
	}
}

int32 UInventoryComponent::AddFromResourceActor(AActor* ResourceActor)
{
	UDataAsset* Resource = nullptr;
	int32 Quantity = 1;

	if (!TryReadResourceFromActor(ResourceActor, Resource, Quantity))
	{
		InventoryComponentPrivate::ScreenMsg(
			FString::Printf(
				TEXT("Pickup FAILED on '%s' — Item is empty and no DA named like the actor was found."),
				ResourceActor ? *ResourceActor->GetName() : TEXT("None")),
			FColor::Red);
		return 0;
	}

	const int32 Added = AddItem(Resource, Quantity);
	if (Added > 0)
	{
		InventoryComponentPrivate::ScreenMsg(
			FString::Printf(TEXT("Picked up %s x%d (inventory now %d)"),
				*Resource->GetName(),
				Added,
				GetItemQuantity(Resource)),
			FColor::Green);

		if (bDestroyActorOnPickup && IsValid(ResourceActor))
		{
			ResourceActor->Destroy();
		}
	}
	else
	{
		InventoryComponentPrivate::ScreenMsg(TEXT("Pickup read OK but AddItem added 0."), FColor::Orange);
	}

	return Added;
}

int32 UInventoryComponent::AddFromResourceActorAmount(AActor* ResourceActor, int32 Quantity)
{
	UDataAsset* Resource = nullptr;
	int32 IgnoredQuantity = 1;

	if (!TryReadResourceFromActor(ResourceActor, Resource, IgnoredQuantity))
	{
		InventoryComponentPrivate::ScreenMsg(
			FString::Printf(
				TEXT("Pickup FAILED on '%s' — Item is empty and no DA named like the actor was found."),
				ResourceActor ? *ResourceActor->GetName() : TEXT("None")),
			FColor::Red);
		return 0;
	}

	const int32 Added = AddItem(Resource, Quantity);
	if (Added > 0 && bDestroyActorOnPickup && IsValid(ResourceActor))
	{
		ResourceActor->Destroy();
	}
	return Added;
}

bool UInventoryComponent::TryReadResourceFromActor(
	AActor* ResourceActor,
	UDataAsset*& OutResource,
	int32& OutQuantity) const
{
	OutResource = nullptr;
	OutQuantity = 1;

	if (!IsValid(ResourceActor))
	{
		return false;
	}

	UClass* ActorClass = ResourceActor->GetClass();

	auto TryProperty = [&](FProperty* Prop)
	{
		if (!Prop)
		{
			return;
		}

		if (UDataAsset* Direct = InventoryComponentPrivate::ReadDataAssetProperty(ResourceActor, Prop))
		{
			OutResource = Direct;
			return;
		}

		if (FStructProperty* StructProp = CastField<FStructProperty>(Prop))
		{
			void* StructPtr = StructProp->ContainerPtrToValuePtr<void>(ResourceActor);
			InventoryComponentPrivate::ReadItemStruct(
				StructPtr,
				StructProp->Struct,
				OutResource,
				OutQuantity);
		}
	};

	// Prefer known names on Resorce_actor / S_ItemStack.
	static const FName Preferred[] = {
		TEXT("Item"),
		TEXT("Resource"),
		TEXT("ResourceDefinition"),
		TEXT("DA_Resource"),
		TEXT("ItemStack"),
		TEXT("Stack"),
	};

	for (const FName& Name : Preferred)
	{
		TryProperty(ActorClass->FindPropertyByName(Name));
		if (OutResource)
		{
			break;
		}
	}

	// Last resort: any DataAsset / S_ItemStack-like property on the actor.
	if (!OutResource)
	{
		for (TFieldIterator<FProperty> It(ActorClass); It; ++It)
		{
			TryProperty(*It);
			if (OutResource)
			{
				break;
			}
		}
	}

	// Optional top-level quantity override.
	static const FName QuantityNames[] = {
		TEXT("Quantity"),
		TEXT("Amount"),
		TEXT("Count"),
		TEXT("ItemQuantity"),
	};
	for (const FName& Name : QuantityNames)
	{
		if (FProperty* QuantityProp = ActorClass->FindPropertyByName(Name))
		{
			InventoryComponentPrivate::ReadIntProperty(ResourceActor, QuantityProp, OutQuantity);
		}
	}

	// Your R_Wood actors often leave Item empty; match DA by name (R_Wood → DA/R_Wood).
	if (!IsValid(OutResource))
	{
		OutResource = FindResourceDAByActorName(ResourceActor);
	}

	if (!IsValid(OutResource))
	{
		return false;
	}

	OutQuantity = FMath::Max(1, OutQuantity);
	return true;
}

UDataAsset* UInventoryComponent::FindResourceDAByActorName(const AActor* ResourceActor) const
{
	if (!IsValid(ResourceActor))
	{
		return nullptr;
	}

	FString AssetName = ResourceActor->GetClass()->GetName();
	AssetName.RemoveFromEnd(TEXT("_C"));
	if (AssetName.IsEmpty())
	{
		return nullptr;
	}

	// Fast path for your project layout (Printf needs a literal format in UE 5.8).
	const FString CandidatePaths[] = {
		FString::Printf(TEXT("/Game/TopDown/MY_staff/DA/%s.%s"), *AssetName, *AssetName),
		FString::Printf(TEXT("/Game/TopDown/MY_staff/Economy/Resources/%s.%s"), *AssetName, *AssetName),
		FString::Printf(TEXT("/Game/TopDown/MY_staff/Economy/%s.%s"), *AssetName, *AssetName),
	};

	for (const FString& Path : CandidatePaths)
	{
		if (UDataAsset* Loaded = LoadObject<UDataAsset>(nullptr, *Path))
		{
			return Loaded;
		}
	}

	// Asset Registry fallback: any DataAsset with the same asset name.
	const FAssetRegistryModule& AssetRegistryModule =
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	const IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FAssetData> Assets;
	AssetRegistry.GetAssetsByClass(UDataAsset::StaticClass()->GetClassPathName(), Assets, true);

	for (const FAssetData& Asset : Assets)
	{
		if (Asset.AssetName != FName(*AssetName))
		{
			continue;
		}

		if (UDataAsset* Loaded = Cast<UDataAsset>(Asset.GetAsset()))
		{
			return Loaded;
		}
	}

	return nullptr;
}

int32 UInventoryComponent::AddItem(UDataAsset* Resource, int32 Quantity)
{
	if (!IsValid(Resource) || Quantity <= 0)
	{
		return 0;
	}

	// Clamp up front so a caller can never add past Max Slots or past the stack limit.
	Quantity = FMath::Min(Quantity, GetFreeSpaceFor(Resource));
	if (Quantity <= 0)
	{
		return 0;
	}

	const int32 StackLimit = ResolveMaxStack(Resource);
	const int32 PreviousTotal = GetItemQuantity(Resource);
	int32 Remaining = Quantity;
	int32 Added = 0;

	for (FInventoryItemStack& Stack : Items)
	{
		if (Stack.Resource != Resource || Stack.Quantity <= 0)
		{
			continue;
		}

		const int32 Room = StackLimit > 0 ? (StackLimit - Stack.Quantity) : Remaining;
		if (Room <= 0)
		{
			continue;
		}

		const int32 ToAdd = FMath::Min(Remaining, Room);
		Stack.Quantity += ToAdd;
		Remaining -= ToAdd;
		Added += ToAdd;

		if (Remaining <= 0)
		{
			break;
		}
	}

	while (Remaining > 0)
	{
		const int32 ToAdd = StackLimit > 0 ? FMath::Min(Remaining, StackLimit) : Remaining;
		Items.Add(FInventoryItemStack(Resource, ToAdd));
		Remaining -= ToAdd;
		Added += ToAdd;
	}

	if (Added > 0)
	{
		OnInventoryChanged.Broadcast(Resource, PreviousTotal, PreviousTotal + Added);
		OnInventoryContentsChanged.Broadcast();
	}

	return Added;
}

int32 UInventoryComponent::RemoveItem(UDataAsset* Resource, int32 Quantity)
{
	if (!IsValid(Resource) || Quantity <= 0)
	{
		return 0;
	}

	const int32 PreviousTotal = GetItemQuantity(Resource);
	if (PreviousTotal <= 0)
	{
		return 0;
	}

	int32 Remaining = Quantity;
	int32 Removed = 0;

	for (int32 Index = Items.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		FInventoryItemStack& Stack = Items[Index];
		if (Stack.Resource != Resource || Stack.Quantity <= 0)
		{
			continue;
		}

		const int32 ToRemove = FMath::Min(Remaining, Stack.Quantity);
		Stack.Quantity -= ToRemove;
		Remaining -= ToRemove;
		Removed += ToRemove;

		if (Stack.Quantity <= 0)
		{
			Items.RemoveAt(Index);
		}
	}

	if (Removed > 0)
	{
		OnInventoryChanged.Broadcast(Resource, PreviousTotal, PreviousTotal - Removed);
		OnInventoryContentsChanged.Broadcast();
	}

	return Removed;
}

void UInventoryComponent::ClearInventory()
{
	if (Items.Num() == 0)
	{
		return;
	}

	Items.Reset();
	OnInventoryReset.Broadcast();
	OnInventoryContentsChanged.Broadcast();
}

bool UInventoryComponent::IsResourceAllowed(const UDataAsset* Resource) const
{
	if (!IsValid(Resource))
	{
		return false;
	}

	if (!bUseResourceFilter)
	{
		return true;
	}

	return AllowedResources.Contains(Resource);
}

void UInventoryComponent::SetAllowedResources(const TArray<UDataAsset*>& InAllowedResources, bool bEnableFilter)
{
	AllowedResources.Reset(InAllowedResources.Num());
	for (UDataAsset* Resource : InAllowedResources)
	{
		if (IsValid(Resource))
		{
			AllowedResources.AddUnique(Resource);
		}
	}

	bUseResourceFilter = bEnableFilter;
}

void UInventoryComponent::ClearResourceFilter()
{
	AllowedResources.Reset();
	bUseResourceFilter = false;
}

bool UInventoryComponent::CanFitAllItems(const TArray<FInventoryItemStack>& StacksToTest) const
{
	// Merge duplicates first: two rows of the same resource must compete for the same space.
	TArray<FInventoryItemStack> Needed;
	for (const FInventoryItemStack& Stack : StacksToTest)
	{
		if (Stack.IsEmpty())
		{
			continue;
		}

		if (FInventoryItemStack* Existing = Needed.FindByPredicate(
			[&Stack](const FInventoryItemStack& Other) { return Other.Resource == Stack.Resource; }))
		{
			Existing->Quantity += Stack.Quantity;
		}
		else
		{
			Needed.Add(FInventoryItemStack(Stack.Resource, Stack.Quantity));
		}
	}

	if (Needed.Num() == 0)
	{
		return true;
	}

	// Simulate on a copy so the real contents are never touched.
	TArray<FInventoryItemStack> Simulated = Items;

	for (const FInventoryItemStack& Stack : Needed)
	{
		if (!IsResourceAllowed(Stack.Resource))
		{
			return false;
		}

		const int32 StackLimit = ResolveMaxStack(Stack.Resource);
		int32 Remaining = Stack.Quantity;

		if (StackLimit > 0)
		{
			for (FInventoryItemStack& Row : Simulated)
			{
				if (Row.Resource != Stack.Resource || Row.Quantity <= 0)
				{
					continue;
				}

				const int32 Room = FMath::Min(Remaining, FMath::Max(0, StackLimit - Row.Quantity));
				Row.Quantity += Room;
				Remaining -= Room;

				if (Remaining <= 0)
				{
					break;
				}
			}
		}
		else
		{
			// Unlimited stack size: an existing row swallows the whole amount.
			if (FInventoryItemStack* Row = Simulated.FindByPredicate(
				[&Stack](const FInventoryItemStack& Other) { return Other.Resource == Stack.Resource && Other.Quantity > 0; }))
			{
				Row->Quantity += Remaining;
				Remaining = 0;
			}
		}

		while (Remaining > 0)
		{
			if (MaxSlots > 0 && Simulated.Num() >= MaxSlots)
			{
				return false;
			}

			const int32 ToAdd = StackLimit > 0 ? FMath::Min(Remaining, StackLimit) : Remaining;
			Simulated.Add(FInventoryItemStack(Stack.Resource, ToAdd));
			Remaining -= ToAdd;
		}
	}

	return true;
}

bool UInventoryComponent::HasAllItems(const TArray<FInventoryItemStack>& RequiredStacks) const
{
	TArray<FInventoryItemStack> Needed;
	for (const FInventoryItemStack& Stack : RequiredStacks)
	{
		if (Stack.IsEmpty())
		{
			continue;
		}

		if (FInventoryItemStack* Existing = Needed.FindByPredicate(
			[&Stack](const FInventoryItemStack& Other) { return Other.Resource == Stack.Resource; }))
		{
			Existing->Quantity += Stack.Quantity;
		}
		else
		{
			Needed.Add(FInventoryItemStack(Stack.Resource, Stack.Quantity));
		}
	}

	for (const FInventoryItemStack& Stack : Needed)
	{
		if (GetItemQuantity(Stack.Resource) < Stack.Quantity)
		{
			return false;
		}
	}

	return true;
}

int32 UInventoryComponent::GetFreeSpaceFor(const UDataAsset* Resource) const
{
	if (!IsValid(Resource))
	{
		return 0;
	}

	// A filtered inventory reports no room at all, which makes Add Item and every
	// transfer path reject the item without any extra checks at the call sites.
	if (!IsResourceAllowed(Resource))
	{
		return 0;
	}

	const int32 StackLimit = ResolveMaxStack(Resource);
	const int32 FreeSlots = MaxSlots > 0 ? FMath::Max(0, MaxSlots - Items.Num()) : TNumericLimits<int32>::Max();

	if (StackLimit <= 0)
	{
		// Stacks are unlimited: one row is enough, so it is only a question of having a row.
		const bool bHasRow = Items.ContainsByPredicate(
			[Resource](const FInventoryItemStack& Stack) { return Stack.Resource == Resource; });
		return (bHasRow || FreeSlots > 0) ? TNumericLimits<int32>::Max() : 0;
	}

	int64 Room = 0;
	for (const FInventoryItemStack& Stack : Items)
	{
		if (Stack.Resource == Resource)
		{
			Room += FMath::Max(0, StackLimit - Stack.Quantity);
		}
	}

	if (MaxSlots > 0)
	{
		Room += static_cast<int64>(FreeSlots) * StackLimit;
	}
	else
	{
		return TNumericLimits<int32>::Max();
	}

	return static_cast<int32>(FMath::Min<int64>(Room, TNumericLimits<int32>::Max()));
}

bool UInventoryComponent::CanAccept(const UDataAsset* Resource, int32 Quantity) const
{
	return GetFreeSpaceFor(Resource) >= FMath::Max(1, Quantity);
}

int32 UInventoryComponent::TransferTo(UInventoryComponent* Target, UDataAsset* Resource, int32 Quantity)
{
	if (!IsValid(Target) || Target == this || !IsValid(Resource) || Quantity <= 0)
	{
		return 0;
	}

	// Output-only inventories refuse deposits, while production code can still Add Item.
	if (!Target->CanReceiveTransfers())
	{
		return 0;
	}

	// Ask the target how much it can really take before anything leaves this inventory,
	// otherwise a full target would swallow the difference.
	const int32 Movable = FMath::Min3(Quantity, GetItemQuantity(Resource), Target->GetFreeSpaceFor(Resource));
	if (Movable <= 0)
	{
		return 0;
	}

	const int32 Removed = RemoveItem(Resource, Movable);
	if (Removed <= 0)
	{
		return 0;
	}

	const int32 Added = Target->AddItem(Resource, Removed);
	if (Added < Removed)
	{
		// Should not happen after the check above, but never lose items if it does.
		AddItem(Resource, Removed - Added);
	}

	return Added;
}

int32 UInventoryComponent::TransferStackTo(UInventoryComponent* Target, int32 StackIndex, int32 Quantity)
{
	const int32 RealIndex = ResolveVisibleStackIndex(StackIndex);
	if (RealIndex == INDEX_NONE)
	{
		return 0;
	}

	const FInventoryItemStack& Stack = Items[RealIndex];
	const int32 ToMove = Quantity > 0 ? FMath::Min(Quantity, Stack.Quantity) : Stack.Quantity;

	return TransferTo(Target, Stack.Resource, ToMove);
}

int32 UInventoryComponent::TransferAllTo(UInventoryComponent* Target)
{
	if (!IsValid(Target) || Target == this)
	{
		return 0;
	}

	// Snapshot first: each transfer mutates Items.
	TArray<FInventoryItemStack> Snapshot = GetItems();

	int32 Moved = 0;
	for (const FInventoryItemStack& Stack : Snapshot)
	{
		Moved += TransferTo(Target, Stack.Resource, Stack.Quantity);
	}

	return Moved;
}

int32 UInventoryComponent::ResolveVisibleStackIndex(int32 VisibleIndex) const
{
	if (VisibleIndex < 0)
	{
		return INDEX_NONE;
	}

	int32 Seen = 0;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].IsEmpty())
		{
			continue;
		}

		if (Seen == VisibleIndex)
		{
			return Index;
		}
		++Seen;
	}

	return INDEX_NONE;
}

int32 UInventoryComponent::GetItemQuantity(const UDataAsset* Resource) const
{
	if (!IsValid(Resource))
	{
		return 0;
	}

	int32 Total = 0;
	for (const FInventoryItemStack& Stack : Items)
	{
		if (Stack.Resource == Resource)
		{
			Total += Stack.Quantity;
		}
	}
	return Total;
}

bool UInventoryComponent::HasItem(const UDataAsset* Resource, int32 Quantity) const
{
	return GetItemQuantity(Resource) >= FMath::Max(1, Quantity);
}

UObject* UInventoryComponent::GetTypedStackResource(
	const FInventoryItemStack& Stack,
	TSubclassOf<UDataAsset> ResourceClass,
	int32& Quantity) const
{
	Quantity = Stack.Quantity;

	if (!IsValid(Stack.Resource))
	{
		return nullptr;
	}

	if (ResourceClass && !Stack.Resource->IsA(ResourceClass))
	{
		return nullptr;
	}

	return Stack.Resource;
}

TArray<FInventoryItemStack> UInventoryComponent::GetItems() const
{
	TArray<FInventoryItemStack> Result;
	Result.Reserve(Items.Num());

	for (const FInventoryItemStack& Stack : Items)
	{
		if (!Stack.IsEmpty())
		{
			Result.Add(Stack);
		}
	}

	return Result;
}

void UInventoryComponent::DebugPrintInventory() const
{
	const AActor* Owner = GetOwner();
	const FString OwnerName = Owner ? Owner->GetName() : TEXT("None");

	if (Items.Num() == 0)
	{
		InventoryComponentPrivate::ScreenMsg(
			FString::Printf(TEXT("[%s] Inventory empty"), *OwnerName),
			FColor::Yellow);
		return;
	}

	InventoryComponentPrivate::ScreenMsg(
		FString::Printf(TEXT("[%s] Inventory (%d stacks):"), *OwnerName, Items.Num()),
		FColor::Cyan);

	for (const FInventoryItemStack& Stack : Items)
	{
		if (Stack.IsEmpty())
		{
			continue;
		}

		InventoryComponentPrivate::ScreenMsg(
			FString::Printf(TEXT("  - %s x%d"), *Stack.Resource->GetName(), Stack.Quantity),
			FColor::Cyan);
	}
}

int32 UInventoryComponent::ResolveMaxStack(const UDataAsset* Resource) const
{
	if (MaxStackSize > 0)
	{
		return MaxStackSize;
	}

	if (!IsValid(Resource))
	{
		return 0;
	}

	if (FProperty* Prop = Resource->GetClass()->FindPropertyByName(TEXT("MaxStackSize")))
	{
		int32 FromDA = 0;
		if (InventoryComponentPrivate::ReadIntProperty(Resource, Prop, FromDA))
		{
			return FMath::Max(0, FromDA);
		}
	}

	return 0;
}
