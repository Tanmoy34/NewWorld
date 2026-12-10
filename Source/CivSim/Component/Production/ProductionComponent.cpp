#include "Component/Production/ProductionComponent.h"

#include "CivSim.h"
#include "Component/Inventory/InventoryComponent.h"
#include "Component/Production/ProductionRecipe.h"
#include "Engine/DataAsset.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "CivSimProduction"

UProductionComponent::UProductionComponent()
{
	// Ticking only ever runs while crafting; every other state is woken by the
	// inventory contents-changed delegates, so an idle building costs nothing.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UProductionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!InputInventory || !OutputInventory)
	{
		AutoDiscoverInventories();
	}

	if (!InputInventory || !OutputInventory)
	{
		const FString Message = FString::Printf(
			TEXT("Production Component on '%s' could not find its inventories (Input: %s, Output: %s). ")
			TEXT("Add two Inventory Components to the Blueprint named '%s' and '%s' (or tag them 'Input' / 'Output'), ")
			TEXT("or call Setup Inventories from the Event Graph."),
			*GetNameSafe(GetOwner()),
			InputInventory ? TEXT("OK") : TEXT("MISSING"),
			OutputInventory ? TEXT("OK") : TEXT("MISSING"),
			*InputInventoryComponentName.ToString(),
			*OutputInventoryComponentName.ToString());

		UE_LOG(LogCivSim, Error, TEXT("%s"), *Message);
		DebugMessage(Message, FColor::Red);
	}
	else
	{
		DebugMessage(
			FString::Printf(TEXT("[%s] Production inventories bound (%s / %s)."),
				*GetNameSafe(GetOwner()),
				*InputInventory->GetName(),
				*OutputInventory->GetName()),
			FColor::Green);
	}

	if (!ActiveRecipe && AvailableRecipes.Num() > 0)
	{
		ActiveRecipe = AvailableRecipes[0];
	}

	bProductionPaused = bStartPaused;

	BindInventoryDelegates();
	ApplyInventorySettings();
	EvaluateProduction();
}

void UProductionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Close();
	UnbindInventoryDelegates();

	Super::EndPlay(EndPlayReason);
}

// --- Inventory discovery & binding ---------------------------------------------

void UProductionComponent::AutoDiscoverInventories()
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return;
	}

	TArray<UInventoryComponent*> Candidates;
	Owner->GetComponents<UInventoryComponent>(Candidates);

	auto FindBy = [&Candidates](TFunctionRef<bool(const UInventoryComponent&)> Predicate) -> UInventoryComponent*
	{
		for (UInventoryComponent* Candidate : Candidates)
		{
			if (IsValid(Candidate) && Predicate(*Candidate))
			{
				return Candidate;
			}
		}
		return nullptr;
	};

	auto Resolve = [&FindBy](const FName ExactName, const FName Tag, const TCHAR* Fragment) -> UInventoryComponent*
	{
		// 1) Exact component name.
		if (UInventoryComponent* Found = FindBy([ExactName](const UInventoryComponent& C) { return C.GetFName() == ExactName; }))
		{
			return Found;
		}

		// 2) Component tag ("Input" / "Output").
		if (UInventoryComponent* Found = FindBy([Tag](const UInventoryComponent& C) { return C.ComponentHasTag(Tag); }))
		{
			return Found;
		}

		// 3) Name simply containing "Input" / "Output".
		return FindBy([Fragment](const UInventoryComponent& C)
		{
			return C.GetName().Contains(Fragment, ESearchCase::IgnoreCase);
		});
	};

	if (!InputInventory)
	{
		InputInventory = Resolve(InputInventoryComponentName, TEXT("Input"), TEXT("Input"));
	}

	if (!OutputInventory)
	{
		OutputInventory = Resolve(OutputInventoryComponentName, TEXT("Output"), TEXT("Output"));
	}

	// A single inventory must never serve as both halves of the building.
	if (InputInventory && InputInventory == OutputInventory)
	{
		OutputInventory = nullptr;
	}
}

void UProductionComponent::SetupInventories(UInventoryComponent* InInputInventory, UInventoryComponent* InOutputInventory)
{
	UnbindInventoryDelegates();

	InputInventory = InInputInventory;
	OutputInventory = (InOutputInventory != InInputInventory) ? InOutputInventory : nullptr;

	if (InputInventory)
	{
		// These are building containers, never world pickups.
		InputInventory->bDestroyActorOnPickup = false;
	}
	if (OutputInventory)
	{
		OutputInventory->bDestroyActorOnPickup = false;
	}

	BindInventoryDelegates();
	ApplyInventorySettings();
	EvaluateProduction();
}

void UProductionComponent::BindInventoryDelegates()
{
	if (InputInventory && !InputInventory->OnInventoryContentsChanged.IsAlreadyBound(this, &UProductionComponent::HandleInventoryContentsChanged))
	{
		InputInventory->OnInventoryContentsChanged.AddDynamic(this, &UProductionComponent::HandleInventoryContentsChanged);
	}

	if (OutputInventory && !OutputInventory->OnInventoryContentsChanged.IsAlreadyBound(this, &UProductionComponent::HandleInventoryContentsChanged))
	{
		OutputInventory->OnInventoryContentsChanged.AddDynamic(this, &UProductionComponent::HandleInventoryContentsChanged);
	}
}

void UProductionComponent::UnbindInventoryDelegates()
{
	if (InputInventory)
	{
		InputInventory->OnInventoryContentsChanged.RemoveDynamic(this, &UProductionComponent::HandleInventoryContentsChanged);
	}

	if (OutputInventory)
	{
		OutputInventory->OnInventoryContentsChanged.RemoveDynamic(this, &UProductionComponent::HandleInventoryContentsChanged);
	}
}

void UProductionComponent::HandleInventoryContentsChanged()
{
	// Our own AddItem / RemoveItem calls also fire this; the guard stops recursion.
	if (bEvaluating)
	{
		return;
	}

	EvaluateProduction();
}

void UProductionComponent::ApplyInventorySettings()
{
	if (InputInventory)
	{
		if (bAutoFilterInputInventory)
		{
			TArray<UDataAsset*> Allowed;

			auto CollectFrom = [&Allowed](const UProductionRecipe* Recipe)
			{
				if (!IsValid(Recipe))
				{
					return;
				}
				for (const FInventoryItemStack& Stack : Recipe->GetValidInputs())
				{
					Allowed.AddUnique(Stack.Resource);
				}
			};

			if (bAllowInputsFromAllAvailableRecipes)
			{
				for (const TObjectPtr<UProductionRecipe>& Recipe : AvailableRecipes)
				{
					CollectFrom(Recipe);
				}
			}
			CollectFrom(ActiveRecipe);

			InputInventory->SetAllowedResources(Allowed, Allowed.Num() > 0);
		}
		else
		{
			InputInventory->ClearResourceFilter();
		}
	}

	if (OutputInventory && bLockOutputTransfersIn)
	{
		// Players may only withdraw; production still deposits through Add Item.
		OutputInventory->bAllowTransferIn = false;
	}
}

UInventoryComponent* UProductionComponent::GetInputInventory() const
{
	return InputInventory;
}

UInventoryComponent* UProductionComponent::GetOutputInventory() const
{
	return OutputInventory;
}

// --- Recipe & production control -------------------------------------------------

TArray<UProductionRecipe*> UProductionComponent::GetAvailableRecipes() const
{
	TArray<UProductionRecipe*> Result;
	Result.Reserve(AvailableRecipes.Num());

	for (const TObjectPtr<UProductionRecipe>& Recipe : AvailableRecipes)
	{
		if (IsValid(Recipe))
		{
			Result.Add(Recipe);
		}
	}

	return Result;
}

bool UProductionComponent::SetActiveRecipe(UProductionRecipe* NewRecipe, bool bRefundInProgressInputs)
{
	if (IsValid(NewRecipe) && !NewRecipe->IsRecipeValid())
	{
		UE_LOG(LogCivSim, Warning,
			TEXT("Production Component on %s refused recipe '%s': it needs a positive Craft Duration and at least one valid input and output."),
			*GetNameSafe(GetOwner()), *NewRecipe->GetName());
		return false;
	}

	if (ActiveRecipe == NewRecipe)
	{
		return true;
	}

	// Any valid recipe is accepted, but an unlisted one is almost always a mistake.
	if (IsValid(NewRecipe) && AvailableRecipes.Num() > 0 && !AvailableRecipes.Contains(NewRecipe))
	{
		UE_LOG(LogCivSim, Warning,
			TEXT("Production Component on %s was given recipe '%s' which is not in Available Recipes. Allowing it; add it to the list to show it in the UI."),
			*GetNameSafe(GetOwner()), *NewRecipe->GetName());
	}

	// Never lose the ingredients of an interrupted cycle.
	if (ConsumedInputsForCurrentCycle.Num() > 0)
	{
		if (bRefundInProgressInputs)
		{
			RefundConsumedInputs();
		}
		else
		{
			ConsumedInputsForCurrentCycle.Reset();
		}
	}

	UProductionRecipe* PreviousRecipe = ActiveRecipe;
	ActiveRecipe = NewRecipe;
	ElapsedCraftTime = 0.f;

	ApplyInventorySettings();
	OnActiveRecipeChanged.Broadcast(PreviousRecipe, ActiveRecipe);
	EvaluateProduction();

	return true;
}

bool UProductionComponent::SetActiveRecipeByIndex(int32 RecipeIndex, bool bRefundInProgressInputs)
{
	if (!AvailableRecipes.IsValidIndex(RecipeIndex))
	{
		UE_LOG(LogCivSim, Warning,
			TEXT("Production Component on %s: recipe index %d is out of range (Available Recipes has %d entries)."),
			*GetNameSafe(GetOwner()), RecipeIndex, AvailableRecipes.Num());
		return false;
	}

	return SetActiveRecipe(AvailableRecipes[RecipeIndex], bRefundInProgressInputs);
}

void UProductionComponent::SetProductionPaused(bool bPaused)
{
	if (bProductionPaused == bPaused)
	{
		return;
	}

	bProductionPaused = bPaused;
	// Elapsed Craft Time is deliberately kept so resuming continues where it stopped.
	EvaluateProduction();
}

void UProductionComponent::ToggleProductionPaused()
{
	SetProductionPaused(!bProductionPaused);
}

void UProductionComponent::CancelCurrentCraft(bool bRefundInputs)
{
	if (bRefundInputs)
	{
		RefundConsumedInputs();
	}
	else
	{
		ConsumedInputsForCurrentCycle.Reset();
	}

	ElapsedCraftTime = 0.f;
	EvaluateProduction();
}

// --- State machine ---------------------------------------------------------------

void UProductionComponent::EvaluateProduction()
{
	if (bEvaluating)
	{
		return;
	}

	TGuardValue<bool> ReentryGuard(bEvaluating, true);

	// Finished goods always take priority: free space means deposit immediately.
	if (PendingOutputs.Num() > 0)
	{
		if (!TryDepositPendingOutputs())
		{
			SetProductionState(EProductionState::OutputBlocked);
			return;
		}
	}

	if (!IsValid(ActiveRecipe) || !ActiveRecipe->IsRecipeValid())
	{
		SetProductionState(EProductionState::Idle);
		return;
	}

	if (bProductionPaused)
	{
		SetProductionState(EProductionState::Paused);
		return;
	}

	if (!InputInventory || !OutputInventory)
	{
		SetProductionState(EProductionState::Idle);
		return;
	}

	// A cycle already in flight just keeps ticking.
	if (ConsumedInputsForCurrentCycle.Num() > 0)
	{
		SetProductionState(EProductionState::Crafting);
		return;
	}

	const TArray<FInventoryItemStack> ValidInputs = ActiveRecipe->GetValidInputs();
	const TArray<FInventoryItemStack> ValidOutputs = ActiveRecipe->GetValidOutputs();

	if (!InputInventory->HasAllItems(ValidInputs))
	{
		SetProductionState(EProductionState::WaitingForInputs);
		return;
	}

	// Inputs are ready, but outputs would not fit: wait without consuming anything.
	if (!OutputInventory->CanFitAllItems(ValidOutputs))
	{
		DebugMessage(
			FString::Printf(TEXT("[%s] Output full - holding ingredients until space is freed."), *GetNameSafe(GetOwner())),
			FColor::Orange);
		SetProductionState(EProductionState::OutputBlocked);
		return;
	}

	if (!ConsumeInputs())
	{
		SetProductionState(EProductionState::WaitingForInputs);
		return;
	}

	ElapsedCraftTime = 0.f;
	DebugMessage(
		FString::Printf(TEXT("[%s] Crafting '%s' (%.1fs)."),
			*GetNameSafe(GetOwner()),
			*ActiveRecipe->GetName(),
			ActiveRecipe->CraftDuration),
		FColor::Cyan);

	SetProductionState(EProductionState::Crafting);
}

bool UProductionComponent::ConsumeInputs()
{
	if (!InputInventory || !IsValid(ActiveRecipe))
	{
		return false;
	}

	const TArray<FInventoryItemStack> ValidInputs = ActiveRecipe->GetValidInputs();

	TArray<FInventoryItemStack> Consumed;
	Consumed.Reserve(ValidInputs.Num());

	for (const FInventoryItemStack& Stack : ValidInputs)
	{
		const int32 Removed = InputInventory->RemoveItem(Stack.Resource, Stack.Quantity);
		if (Removed > 0)
		{
			Consumed.Add(FInventoryItemStack(Stack.Resource, Removed));
		}

		if (Removed < Stack.Quantity)
		{
			// Should not happen after Has All Items, but put everything back if it does.
			ConsumedInputsForCurrentCycle = MoveTemp(Consumed);
			RefundConsumedInputs();
			return false;
		}
	}

	ConsumedInputsForCurrentCycle = MoveTemp(Consumed);
	return true;
}

void UProductionComponent::RefundConsumedInputs()
{
	if (ConsumedInputsForCurrentCycle.Num() == 0)
	{
		return;
	}

	if (InputInventory)
	{
		// Bypass the whitelist while refunding: after a recipe switch the old ingredient
		// is no longer allowed, and a refused refund would destroy the player's items.
		const bool bSavedFilter = InputInventory->bUseResourceFilter;
		InputInventory->bUseResourceFilter = false;

		for (const FInventoryItemStack& Stack : ConsumedInputsForCurrentCycle)
		{
			InputInventory->AddItem(Stack.Resource, Stack.Quantity);
		}

		InputInventory->bUseResourceFilter = bSavedFilter;
	}

	ConsumedInputsForCurrentCycle.Reset();
}

bool UProductionComponent::TryDepositPendingOutputs()
{
	if (PendingOutputs.Num() == 0)
	{
		return true;
	}

	if (!OutputInventory || !OutputInventory->CanFitAllItems(PendingOutputs))
	{
		return false;
	}

	for (const FInventoryItemStack& Stack : PendingOutputs)
	{
		OutputInventory->AddItem(Stack.Resource, Stack.Quantity);
	}

	PendingOutputs.Reset();
	++CompletedCycles;
	ElapsedCraftTime = 0.f;

	DebugMessage(
		FString::Printf(TEXT("[%s] Craft complete (cycle %d) - outputs deposited."),
			*GetNameSafe(GetOwner()), CompletedCycles),
		FColor::Green);

	OnCraftCompleted.Broadcast(ActiveRecipe, CompletedCycles);
	return true;
}

void UProductionComponent::SetProductionState(EProductionState NewState)
{
	if (ProductionState == NewState)
	{
		UpdateTickEnabled();
		return;
	}

	const EProductionState OldState = ProductionState;
	ProductionState = NewState;
	UpdateTickEnabled();

	OnProductionStateChanged.Broadcast(OldState, NewState);
}

void UProductionComponent::UpdateTickEnabled()
{
	SetComponentTickEnabled(ProductionState == EProductionState::Crafting);
}

void UProductionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (ProductionState != EProductionState::Crafting || !IsValid(ActiveRecipe))
	{
		return;
	}

	ElapsedCraftTime += GetProductionDeltaTime(DeltaTime);

	if (ElapsedCraftTime < ActiveRecipe->CraftDuration)
	{
		return;
	}

	// Cycle finished: the ingredients are spent, so the outputs now exist no matter what.
	PendingOutputs = ActiveRecipe->GetValidOutputs();
	ConsumedInputsForCurrentCycle.Reset();
	ElapsedCraftTime = ActiveRecipe->CraftDuration;

	EvaluateProduction();
}

float UProductionComponent::GetProductionDeltaTime(float RawDeltaTime) const
{
	return RawDeltaTime * FMath::Max(0.f, ProductionSpeedMultiplier);
}

// --- Queries ----------------------------------------------------------------------

float UProductionComponent::GetCurrentCraftDuration() const
{
	return IsValid(ActiveRecipe) ? ActiveRecipe->CraftDuration : 0.f;
}

float UProductionComponent::GetRemainingCraftTime() const
{
	const float Duration = GetCurrentCraftDuration();
	if (Duration <= 0.f)
	{
		return 0.f;
	}

	const float RemainingRecipeTime = FMath::Max(0.f, Duration - ElapsedCraftTime);
	const float Speed = FMath::Max(KINDA_SMALL_NUMBER, ProductionSpeedMultiplier);
	return RemainingRecipeTime / Speed;
}

float UProductionComponent::GetProgressNormalized() const
{
	// Finished goods waiting for room read as a full bar.
	if (PendingOutputs.Num() > 0)
	{
		return 1.f;
	}

	const float Duration = GetCurrentCraftDuration();
	if (Duration <= 0.f)
	{
		return 0.f;
	}

	return FMath::Clamp(ElapsedCraftTime / Duration, 0.f, 1.f);
}

bool UProductionComponent::HasRequiredInputs() const
{
	if (!InputInventory || !IsValid(ActiveRecipe))
	{
		return false;
	}

	return InputInventory->HasAllItems(ActiveRecipe->GetValidInputs());
}

bool UProductionComponent::CanOutputFit() const
{
	if (!OutputInventory)
	{
		return false;
	}

	if (PendingOutputs.Num() > 0)
	{
		return OutputInventory->CanFitAllItems(PendingOutputs);
	}

	if (!IsValid(ActiveRecipe))
	{
		return false;
	}

	return OutputInventory->CanFitAllItems(ActiveRecipe->GetValidOutputs());
}

FText UProductionComponent::GetStatusText() const
{
	switch (ProductionState)
	{
	case EProductionState::Paused:
		return LOCTEXT("StatusPaused", "Paused");
	case EProductionState::WaitingForInputs:
		return LOCTEXT("StatusWaiting", "Waiting for Inputs");
	case EProductionState::Crafting:
		return LOCTEXT("StatusCrafting", "Crafting...");
	case EProductionState::OutputBlocked:
		return LOCTEXT("StatusOutputFull", "Output Full");
	case EProductionState::Idle:
	default:
		return LOCTEXT("StatusNoRecipe", "No Recipe");
	}
}

// --- Player UI open / close --------------------------------------------------------

UInventoryComponent* UProductionComponent::GetUserInventory() const
{
	APawn* User = CurrentUser.Get();
	return User ? User->FindComponentByClass<UInventoryComponent>() : nullptr;
}

bool UProductionComponent::OpenFor(APawn* User)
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

	OnProductionOpenChanged.Broadcast(true, User);
	return true;
}

void UProductionComponent::Close()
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
	OnProductionOpenChanged.Broadcast(false, User);
}

bool UProductionComponent::ToggleFor(APawn* User)
{
	if (CurrentUser.Get() == User)
	{
		Close();
		return false;
	}

	return OpenFor(User);
}

// --- Debug ---------------------------------------------------------------------------

void UProductionComponent::DebugMessage(const FString& Message, const FColor& Color) const
{
	if (!bDebugScreenMessages)
	{
		return;
	}

	UE_LOG(LogCivSim, Log, TEXT("%s"), *Message);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, Color, Message);
	}
}

void UProductionComponent::DebugPrintProductionStatus() const
{
	auto Print = [](const FString& Line, const FColor& Color)
	{
		UE_LOG(LogCivSim, Log, TEXT("%s"), *Line);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.f, Color, Line);
		}
	};

	Print(FString::Printf(TEXT("[%s] Production status"), *GetNameSafe(GetOwner())), FColor::Cyan);
	Print(FString::Printf(TEXT("  State: %s | Recipe: %s | Progress: %.0f%% | Cycles: %d"),
		*GetStatusText().ToString(),
		*GetNameSafe(ActiveRecipe),
		GetProgressNormalized() * 100.f,
		CompletedCycles), FColor::Cyan);

	auto PrintInventory = [&Print](const TCHAR* Label, const UInventoryComponent* Inventory)
	{
		if (!Inventory)
		{
			Print(FString::Printf(TEXT("  %s: MISSING"), Label), FColor::Red);
			return;
		}

		const TArray<FInventoryItemStack> Contents = Inventory->GetItems();
		if (Contents.Num() == 0)
		{
			Print(FString::Printf(TEXT("  %s: empty"), Label), FColor::Yellow);
			return;
		}

		Print(FString::Printf(TEXT("  %s:"), Label), FColor::Yellow);
		for (const FInventoryItemStack& Stack : Contents)
		{
			Print(FString::Printf(TEXT("    - %s x%d"), *GetNameSafe(Stack.Resource), Stack.Quantity), FColor::Yellow);
		}
	};

	PrintInventory(TEXT("Input"), InputInventory);
	PrintInventory(TEXT("Output"), OutputInventory);

	for (const FInventoryItemStack& Stack : PendingOutputs)
	{
		Print(FString::Printf(TEXT("  Pending output: %s x%d"), *GetNameSafe(Stack.Resource), Stack.Quantity), FColor::Orange);
	}
}

#undef LOCTEXT_NAMESPACE
