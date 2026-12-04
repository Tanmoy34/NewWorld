#include "UI/Map/Inventory/PlayerInventorySubsystem.h"

#include "UI/Map/Inventory/PlayerInventoryWidget.h"

#include "CivSim.h"
#include "Economy/Resources/InventoryComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Widgets/Layout/Anchors.h"
#include "TimerManager.h"

TSubclassOf<UPlayerInventoryWidget> UPlayerInventorySubsystem::ResolveWidgetClass() const
{
	if (UClass* WidgetClass = LoadClass<UPlayerInventoryWidget>(
		nullptr,
		TEXT("/Game/TopDown/MY_staff/UI/WBP_PlayerInventory.WBP_PlayerInventory_C")))
	{
		return WidgetClass;
	}

	return UPlayerInventoryWidget::StaticClass();
}

void UPlayerInventorySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!InWorld.IsGameWorld())
	{
		return;
	}

	TryBindToggle();
}

void UPlayerInventorySubsystem::TryBindToggle()
{
	if (bBound)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PlayerController = World->GetFirstPlayerController();
	UEnhancedInputComponent* EnhancedInput = PlayerController
		? Cast<UEnhancedInputComponent>(PlayerController->InputComponent)
		: nullptr;

	if (!EnhancedInput)
	{
		if (++BindAttempts >= MaxBindAttempts)
		{
			UE_LOG(LogCivSim, Warning, TEXT("PlayerInventorySubsystem could not bind AI_Player_inventory."));
			return;
		}

		World->GetTimerManager().SetTimer(
			BindRetryHandle,
			this,
			&UPlayerInventorySubsystem::TryBindToggle,
			BindRetryInterval,
			false);
		return;
	}

	UInputAction* ToggleAction = LoadObject<UInputAction>(
		nullptr,
		TEXT("/Game/TopDown/MY_staff/INput/AI_Player_inventory.AI_Player_inventory"));

	if (!ToggleAction)
	{
		UE_LOG(LogCivSim, Warning, TEXT("PlayerInventorySubsystem could not load AI_Player_inventory."));
		return;
	}

	EnhancedInput->BindActionValueLambda(
		ToggleAction,
		ETriggerEvent::Started,
		[this](const FInputActionValue&)
		{
			HandleToggle();
		});
	bBound = true;
}

void UPlayerInventorySubsystem::SuppressToggleThisFrame()
{
	SuppressedToggleFrame = GFrameCounter;
}

void UPlayerInventorySubsystem::HandleToggle()
{
	if (SuppressedToggleFrame == GFrameCounter)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PlayerController = World->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}

	if (!InventoryWidget)
	{
		InventoryWidget = CreateWidget<UPlayerInventoryWidget>(
			PlayerController,
			ResolveWidgetClass());
		if (!InventoryWidget)
		{
			return;
		}
	}

	if (InventoryWidget->IsInViewport())
	{
		InventoryWidget->SetStorageInventory(nullptr);
		InventoryWidget->RemoveFromParent();
		return;
	}

	ShowInventory(PlayerController, nullptr);
}

void UPlayerInventorySubsystem::OpenStorage(UInventoryComponent* StorageInventory)
{
	UWorld* World = GetWorld();
	APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	if (!PlayerController || !StorageInventory)
	{
		return;
	}

	ShowInventory(PlayerController, StorageInventory);
}

void UPlayerInventorySubsystem::ShowInventory(APlayerController* PlayerController, UInventoryComponent* StorageInventory)
{
	if (!PlayerController)
	{
		return;
	}

	if (!InventoryWidget)
	{
		InventoryWidget = CreateWidget<UPlayerInventoryWidget>(
			PlayerController,
			ResolveWidgetClass());
		if (!InventoryWidget)
		{
			return;
		}
	}

	APawn* Pawn = PlayerController->GetPawn();
	UInventoryComponent* Inventory = Pawn
		? Pawn->FindComponentByClass<UInventoryComponent>()
		: nullptr;
	InventoryWidget->SetInventory(Inventory);
	InventoryWidget->SetStorageInventory(StorageInventory);

	if (InventoryWidget->IsInViewport())
	{
		return;
	}

	InventoryWidget->AddToViewport(10);
	InventoryWidget->SetAnchorsInViewport(FAnchors(0.f, 0.f, 1.f, 1.f));
	InventoryWidget->SetAlignmentInViewport(FVector2D::ZeroVector);
}
