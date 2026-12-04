#include "UI/Map/Inventory/PlayerInventoryWidget.h"

#include "UI/Map/Inventory/PlayerInventorySubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/ContentWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Economy/Resources/InventoryComponent.h"
#include "Economy/Resources/ItemStack.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "Component/Survival/SurvivalComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

namespace
{
	FSlateFontInfo InventoryFont(int32 Size)
	{
		return FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FName& Name, const FString& Content, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text->SetText(FText::FromString(Content));
		Text->SetFont(InventoryFont(Size));
		Text->SetColorAndOpacity(FSlateColor(Color));
		return Text;
	}
}

UPlayerInventoryWidget::UPlayerInventoryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsFocusable = true;
}

void UPlayerInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::Visible);

	UWidgetTree* Tree = WidgetTree.Get();

	UOverlay* Screen = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Screen"));
	Tree->RootWidget = Screen;

	UBorder* Dim = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.62f));
	Dim->SetVisibility(ESlateVisibility::Visible);
	if (UOverlaySlot* DimSlot = Screen->AddChildToOverlay(Dim))
	{
		DimSlot->SetHorizontalAlignment(HAlign_Fill);
		DimSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.07f, 0.08f, 0.07f, 0.96f));
	Panel->SetPadding(FMargin(18.f));
	Panel->SetVisibility(ESlateVisibility::Visible);
	if (UOverlaySlot* PanelSlot = Screen->AddChildToOverlay(Panel))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Fill);
		PanelSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* Column = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	UHorizontalBox* Needs = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Needs"));
	if (UVerticalBoxSlot* NeedsSlot = Column->AddChildToVerticalBox(Needs))
	{
		NeedsSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 8.f));
	}

	auto AddNeed = [Tree, Needs](const FName& Name, const TCHAR* Label, const FLinearColor& Color, TObjectPtr<UTextBlock>& Text, TObjectPtr<UProgressBar>& Bar)
	{
		UVerticalBox* NeedColumn = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), Name);
		Text = MakeText(Tree, *FString::Printf(TEXT("%sText"), *Name.ToString()), Label, 13, Color);
		NeedColumn->AddChildToVerticalBox(Text);

		Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("%sBar"), *Name.ToString()));
		Bar->SetPercent(1.f);
		Bar->SetFillColorAndOpacity(Color);
		if (UVerticalBoxSlot* BarSlot = NeedColumn->AddChildToVerticalBox(Bar))
		{
			BarSlot->SetPadding(FMargin(0.f, 4.f, 16.f, 0.f));
		}

		if (UHorizontalBoxSlot* NeedSlot = Needs->AddChildToHorizontalBox(NeedColumn))
		{
			NeedSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
	};

	AddNeed(TEXT("Health"), TEXT("Health 100"), FLinearColor(0.78f, 0.24f, 0.2f), HealthText, HealthBar);
	AddNeed(TEXT("Food"), TEXT("Food 100"), FLinearColor(0.86f, 0.58f, 0.18f), FoodText, FoodBar);
	AddNeed(TEXT("Water"), TEXT("Water 100"), FLinearColor(0.28f, 0.58f, 0.86f), WaterText, WaterBar);
	AddNeed(TEXT("Comfort"), TEXT("Comfortable 100"), FLinearColor(0.45f, 0.7f, 0.32f), ComfortText, ComfortBar);

	UHorizontalBox* Body = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Body"));
	if (UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(Body))
	{
		BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BodySlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}

	UVerticalBox* PlayerColumn = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlayerColumn"));
	if (UHorizontalBoxSlot* PlayerSlot = Body->AddChildToHorizontalBox(PlayerColumn))
	{
		PlayerSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		PlayerSlot->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
	}

	PlayerColumn->AddChildToVerticalBox(
		MakeText(Tree, TEXT("Title"), TEXT("INVENTORY"), 18, FLinearColor(0.82f, 0.84f, 0.78f)));

	StoreHint = MakeText(
		Tree,
		TEXT("StoreHint"),
		TEXT("Click your item to store it. Click storage to take it back."),
		13,
		FLinearColor(0.78f, 0.9f, 0.55f));
	StoreHint->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* HintSlot = PlayerColumn->AddChildToVerticalBox(StoreHint))
	{
		HintSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}

	WeightBar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("WeightBar"));
	WeightBar->SetPercent(0.f);
	WeightBar->SetFillColorAndOpacity(FLinearColor(0.45f, 0.62f, 0.28f, 1.f));
	if (UVerticalBoxSlot* BarSlot = PlayerColumn->AddChildToVerticalBox(WeightBar))
	{
		BarSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 4.f));
	}

	WeightText = MakeText(Tree, TEXT("Weight"), TEXT("0 / 0"), 12, FLinearColor(0.62f, 0.64f, 0.58f));
	if (UVerticalBoxSlot* WeightSlot = PlayerColumn->AddChildToVerticalBox(WeightText))
	{
		WeightSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	SlotGrid = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("SlotGrid"));
	SlotGrid->SetSlotPadding(FMargin(4.f));
	SlotGrid->SetMinDesiredSlotWidth(SlotSize);
	SlotGrid->SetMinDesiredSlotHeight(SlotHeight);
	PlayerColumn->AddChildToVerticalBox(SlotGrid);

	UVerticalBox* StorageBox = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StorageColumn"));
	StorageColumn = StorageBox;
	StorageBox->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* StorageSlot = Body->AddChildToHorizontalBox(StorageBox))
	{
		StorageSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	StorageBox->AddChildToVerticalBox(
		MakeText(Tree, TEXT("StorageTitle"), TEXT("STORAGE"), 18, FLinearColor(0.82f, 0.84f, 0.78f)));

	StorageWeightBar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("StorageWeightBar"));
	StorageWeightBar->SetPercent(0.f);
	StorageWeightBar->SetFillColorAndOpacity(FLinearColor(0.45f, 0.62f, 0.28f, 1.f));
	if (UVerticalBoxSlot* StorageBarSlot = StorageBox->AddChildToVerticalBox(StorageWeightBar))
	{
		StorageBarSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 4.f));
	}

	StorageWeightText = MakeText(Tree, TEXT("StorageWeight"), TEXT("0 / 0"), 12, FLinearColor(0.62f, 0.64f, 0.58f));
	if (UVerticalBoxSlot* StorageWeightSlot = StorageBox->AddChildToVerticalBox(StorageWeightText))
	{
		StorageWeightSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	StorageGrid = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("StorageGrid"));
	StorageGrid->SetSlotPadding(FMargin(4.f));
	StorageGrid->SetMinDesiredSlotWidth(SlotSize);
	StorageGrid->SetMinDesiredSlotHeight(SlotHeight);
	StorageBox->AddChildToVerticalBox(StorageGrid);
}

FReply UPlayerInventoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Tab)
	{
		// The press that opened the screen also lands here. Keep it open.
		if (OpenedOnFrame != GFrameCounter)
		{
			if (UWorld* World = GetWorld())
			{
				if (UPlayerInventorySubsystem* Subsystem = World->GetSubsystem<UPlayerInventorySubsystem>())
				{
					Subsystem->SuppressToggleThisFrame();
				}
			}
			RemoveFromParent();
		}
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UPlayerInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	OpenedOnFrame = GFrameCounter;
	SetGameplayInputBlocked(true);
}

void UPlayerInventoryWidget::NativeDestruct()
{
	SetGameplayInputBlocked(false);
	UnbindSurvival();
	UnbindStorage();
	UnbindInventory();
	Super::NativeDestruct();
}

void UPlayerInventoryWidget::SetGameplayInputBlocked(bool bBlocked)
{
	if (bGameplayInputBlocked == bBlocked)
	{
		return;
	}

	APlayerController* PlayerController = GetOwningPlayer();
	if (!PlayerController)
	{
		return;
	}

	bGameplayInputBlocked = bBlocked;
	PlayerController->SetIgnoreMoveInput(bBlocked);
	PlayerController->SetIgnoreLookInput(bBlocked);
	PlayerController->bShowMouseCursor = true;

	if (bBlocked)
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerController->SetInputMode(InputMode);
		CancelMovement();

		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				MovementBlockHandle,
				this,
				&UPlayerInventoryWidget::CancelMovement,
				0.05f,
				true);
		}
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MovementBlockHandle);
	}

	CancelMovement();

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(InputMode);
}

void UPlayerInventoryWidget::CancelMovement()
{
	APlayerController* PlayerController = GetOwningPlayer();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!PlayerController || !Pawn)
	{
		return;
	}

	PlayerController->StopMovement();

	if (UPawnMovementComponent* Movement = Pawn->GetMovementComponent())
	{
		Movement->StopMovementImmediately();
	}

	if (UPathFollowingComponent* Path = PlayerController->FindComponentByClass<UPathFollowingComponent>())
	{
		Path->AbortMove(*this, FPathFollowingResultFlags::OwnerFinished);
	}
}

void UPlayerInventoryWidget::SetInventory(UInventoryComponent* InInventory)
{
	if (Inventory == InInventory)
	{
		BindSurvival();
		Refresh();
		return;
	}

	UnbindInventory();
	Inventory = InInventory;

	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &UPlayerInventoryWidget::HandleInventoryChanged);
		Inventory->OnInventoryReset.AddDynamic(this, &UPlayerInventoryWidget::HandleInventoryReset);
	}

	BindSurvival();
	Refresh();
}

void UPlayerInventoryWidget::SetStorageInventory(UInventoryComponent* InStorage)
{
	if (StorageInventory == InStorage)
	{
		Refresh();
		return;
	}

	UnbindStorage();
	StorageInventory = InStorage;

	if (StorageInventory)
	{
		StorageInventory->OnInventoryChanged.AddDynamic(this, &UPlayerInventoryWidget::HandleInventoryChanged);
		StorageInventory->OnInventoryReset.AddDynamic(this, &UPlayerInventoryWidget::HandleInventoryReset);
	}

	if (StorageColumn)
	{
		StorageColumn->SetVisibility(StorageInventory ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (StoreHint)
	{
		StoreHint->SetVisibility(StorageInventory ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	Refresh();
}

void UPlayerInventoryWidget::UnbindStorage()
{
	if (!StorageInventory)
	{
		return;
	}

	StorageInventory->OnInventoryChanged.RemoveDynamic(this, &UPlayerInventoryWidget::HandleInventoryChanged);
	StorageInventory->OnInventoryReset.RemoveDynamic(this, &UPlayerInventoryWidget::HandleInventoryReset);
	StorageInventory = nullptr;
}

void UPlayerInventoryWidget::DepositResource(UResourceDefinition* Resource)
{
	if (!Inventory || !StorageInventory || !IsValid(Resource))
	{
		return;
	}

	const int32 Owned = Inventory->GetResourceQuantity(Resource);
	const int32 Moved = StorageInventory->AddResource(Resource, Owned);
	if (Moved <= 0)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, TEXT("Storage full"));
		}
		return;
	}

	Inventory->RemoveResource(Resource, Moved);
}

void UPlayerInventoryWidget::WithdrawResource(UResourceDefinition* Resource)
{
	if (!Inventory || !StorageInventory || !IsValid(Resource))
	{
		return;
	}

	const int32 Stored = StorageInventory->GetResourceQuantity(Resource);
	const int32 Moved = Inventory->AddResource(Resource, Stored);
	if (Moved <= 0)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, TEXT("Inventory full"));
		}
		return;
	}

	StorageInventory->RemoveResource(Resource, Moved);
}

void UPlayerInventoryWidget::ConsumeResource(UResourceDefinition* Resource)
{
	if (!Inventory || !Survival || !IsValid(Resource) || !Resource->bIsConsumable)
	{
		return;
	}

	if (Inventory->RemoveResource(Resource, 1) <= 0)
	{
		return;
	}

	Resource->ApplyConsumption(Survival, 1);
}

void UPlayerInventoryWidget::UnbindInventory()
{
	if (!Inventory)
	{
		return;
	}

	Inventory->OnInventoryChanged.RemoveDynamic(this, &UPlayerInventoryWidget::HandleInventoryChanged);
	Inventory->OnInventoryReset.RemoveDynamic(this, &UPlayerInventoryWidget::HandleInventoryReset);
	Inventory = nullptr;
}

void UPlayerInventoryWidget::HandleInventoryChanged(UResourceDefinition* Resource, int32 PreviousQuantity, int32 NewQuantity)
{
	Refresh();
}

void UPlayerInventoryWidget::HandleInventoryReset()
{
	Refresh();
}

void UPlayerInventoryWidget::BindSurvival()
{
	UnbindSurvival();

	const AActor* Owner = Inventory ? Inventory->GetOwner() : nullptr;
	Survival = Owner ? Owner->FindComponentByClass<USurvivalComponent>() : nullptr;
	if (Survival)
	{
		Survival->OnSurvivalChanged.AddDynamic(this, &UPlayerInventoryWidget::HandleSurvivalChanged);
	}
}

void UPlayerInventoryWidget::UnbindSurvival()
{
	if (!Survival)
	{
		return;
	}

	Survival->OnSurvivalChanged.RemoveDynamic(this, &UPlayerInventoryWidget::HandleSurvivalChanged);
	Survival = nullptr;
}

void UPlayerInventoryWidget::HandleSurvivalChanged()
{
	RefreshSurvival();
}

void UPlayerInventoryWidget::RefreshSurvival()
{
	auto ShowNeed = [](UTextBlock* Text, UProgressBar* Bar, const FString& Label, float Value, const FLinearColor& Color)
	{
		if (!Text || !Bar)
		{
			return;
		}

		const float Clamped = FMath::Clamp(Value, 0.f, 100.f);
		Text->SetText(FText::FromString(FString::Printf(TEXT("%s %.0f"), *Label, Clamped)));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Bar->SetPercent(Clamped / 100.f);
		Bar->SetFillColorAndOpacity(Color);
	};

	if (!Survival)
	{
		ShowNeed(HealthText, HealthBar, TEXT("Health"), 0.f, FLinearColor(0.45f, 0.45f, 0.45f));
		ShowNeed(FoodText, FoodBar, TEXT("Food"), 0.f, FLinearColor(0.45f, 0.45f, 0.45f));
		ShowNeed(WaterText, WaterBar, TEXT("Water"), 0.f, FLinearColor(0.45f, 0.45f, 0.45f));
		ShowNeed(ComfortText, ComfortBar, TEXT("Comfort"), 0.f, FLinearColor(0.45f, 0.45f, 0.45f));
		return;
	}

	const FString HealthLabel = Survival->IsAlive() ? TEXT("Health") : TEXT("Dead");
	ShowNeed(HealthText, HealthBar, HealthLabel, Survival->GetHealth(), FLinearColor(0.78f, 0.24f, 0.2f));
	ShowNeed(FoodText, FoodBar, TEXT("Food"), Survival->GetFood(), FLinearColor(0.86f, 0.58f, 0.18f));
	ShowNeed(WaterText, WaterBar, TEXT("Water"), Survival->GetWater(), FLinearColor(0.28f, 0.58f, 0.86f));

	FString ComfortLabel = TEXT("Comfortable");
	FLinearColor ComfortColor(0.45f, 0.7f, 0.32f);
	switch (Survival->GetComfortState())
	{
	case EComfortState::Cold:
		ComfortLabel = TEXT("Cold");
		ComfortColor = FLinearColor(0.45f, 0.7f, 0.9f);
		break;
	case EComfortState::Hot:
		ComfortLabel = TEXT("Hot");
		ComfortColor = FLinearColor(0.9f, 0.45f, 0.2f);
		break;
	default:
		break;
	}
	ShowNeed(ComfortText, ComfortBar, ComfortLabel, Survival->GetComfort(), ComfortColor);
}

void UPlayerInventoryWidget::Refresh()
{
	if (!SlotGrid || !WeightText || !WeightBar)
	{
		return;
	}

	TArray<FItemStack> Stacks;
	if (Inventory)
	{
		const float CurrentWeight = Inventory->GetCurrentWeight();
		const float MaxWeight = Inventory->GetMaxWeight();
		WeightBar->SetPercent(MaxWeight <= 0.f ? 0.f : FMath::Clamp(CurrentWeight / MaxWeight, 0.f, 1.f));
		WeightText->SetText(FText::FromString(
			MaxWeight <= 0.f
				? FString::Printf(TEXT("%.0f"), CurrentWeight)
				: FString::Printf(TEXT("%.0f / %.0f"), CurrentWeight, MaxWeight)));
		Stacks = Inventory->GetCurrentInventoryData();
		RefreshSurvival();
	}
	else
	{
		WeightBar->SetPercent(0.f);
		WeightText->SetText(FText::FromString(TEXT("No inventory")));
		RefreshSurvival();
	}

	Stacks.RemoveAll([](const FItemStack& Stack)
	{
		return !IsValid(Stack.Resource) || Stack.Quantity <= 0;
	});

	FillGrid(SlotGrid, Stacks, StorageInventory != nullptr);
	RefreshStorage();
}

void UPlayerInventoryWidget::RefreshStorage()
{
	if (!StorageGrid || !StorageWeightText || !StorageWeightBar)
	{
		return;
	}

	TArray<FItemStack> Stacks;
	if (StorageInventory)
	{
		const float CurrentWeight = StorageInventory->GetCurrentWeight();
		const float MaxWeight = StorageInventory->GetMaxWeight();
		StorageWeightBar->SetPercent(MaxWeight <= 0.f ? 0.f : FMath::Clamp(CurrentWeight / MaxWeight, 0.f, 1.f));
		StorageWeightText->SetText(FText::FromString(
			MaxWeight <= 0.f
				? FString::Printf(TEXT("%.0f"), CurrentWeight)
				: FString::Printf(TEXT("%.0f / %.0f"), CurrentWeight, MaxWeight)));
		Stacks = StorageInventory->GetCurrentInventoryData();
	}
	else
	{
		StorageWeightBar->SetPercent(0.f);
		StorageWeightText->SetText(FText::FromString(TEXT("0 / 0")));
	}

	Stacks.RemoveAll([](const FItemStack& Stack)
	{
		return !IsValid(Stack.Resource) || Stack.Quantity <= 0;
	});

	FillGrid(StorageGrid, Stacks, true);
}

void UPlayerInventoryWidget::FillGrid(UUniformGridPanel* Grid, const TArray<FItemStack>& Stacks, bool bDepositOnClick)
{
	if (!Grid)
	{
		return;
	}

	UWidgetTree* Tree = WidgetTree.Get();
	if (!Tree)
	{
		return;
	}

	const TArray<UWidget*> OldSlots = Grid->GetAllChildren();
	Grid->ClearChildren();
	for (UWidget* OldSlot : OldSlots)
	{
		Tree->RemoveWidget(OldSlot);
	}

	const int32 Generation = ++GridBuildGeneration;
	const FString Prefix = FString::Printf(TEXT("%s_%d"), *Grid->GetName(), Generation);
	const int32 SlotCount = FMath::Max(
		MinimumSlots,
		FMath::DivideAndRoundUp(FMath::Max(Stacks.Num(), 1), Columns) * Columns);

	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		const int32 Row = Index / Columns;
		const int32 Column = Index % Columns;
		const bool bFilled = Stacks.IsValidIndex(Index);

		USizeBox* SlotSizeBox = Tree->ConstructWidget<USizeBox>(
			USizeBox::StaticClass(),
			*FString::Printf(TEXT("%s_Size_%d"), *Prefix, Index));
		SlotSizeBox->SetWidthOverride(SlotSize);
		SlotSizeBox->SetHeightOverride(SlotHeight);

		const bool bShowConsume = bFilled
			&& Grid == SlotGrid
			&& IsValid(Stacks[Index].Resource)
			&& Stacks[Index].Resource->bIsConsumable;

		UOverlay* SlotRoot = Tree->ConstructWidget<UOverlay>(
			UOverlay::StaticClass(),
			*FString::Printf(TEXT("%s_Root_%d"), *Prefix, Index));
		SlotSizeBox->SetContent(SlotRoot);

		UContentWidget* SlotContent = nullptr;
		const bool bWithdraw = bFilled && bDepositOnClick && Grid == StorageGrid;
		const bool bDeposit = bFilled && bDepositOnClick && Grid == SlotGrid;
		if (bDeposit || bWithdraw)
		{
			UInventorySlotButton* SlotButton = Tree->ConstructWidget<UInventorySlotButton>(
				UInventorySlotButton::StaticClass(),
				*FString::Printf(TEXT("%s_Button_%d"), *Prefix, Index));
			SlotButton->Configure(Stacks[Index].Resource, this, bWithdraw);
			SlotButton->SetBackgroundColor(FLinearColor(0.14f, 0.15f, 0.13f, 1.f));
			SlotContent = SlotButton;
		}
		else
		{
			UBorder* SlotBorder = Tree->ConstructWidget<UBorder>(
				UBorder::StaticClass(),
				*FString::Printf(TEXT("%s_Slot_%d"), *Prefix, Index));
			SlotBorder->SetBrushColor(FLinearColor(0.14f, 0.15f, 0.13f, 1.f));
			SlotBorder->SetPadding(FMargin(4.f));
			SlotContent = SlotBorder;
		}

		if (UOverlaySlot* BackgroundSlot = SlotRoot->AddChildToOverlay(SlotContent))
		{
			BackgroundSlot->SetHorizontalAlignment(HAlign_Fill);
			BackgroundSlot->SetVerticalAlignment(VAlign_Fill);
		}

		if (bFilled && SlotContent)
		{
			const FItemStack& Stack = Stacks[Index];
			const FString Label = Stack.Resource->DisplayName.IsEmpty()
				? Stack.Resource->ResourceId.ToString()
				: Stack.Resource->DisplayName.ToString();
			SlotContent->SetToolTipText(FText::FromString(
				FString::Printf(TEXT("%s x%d"), *Label, Stack.Quantity)));

			UOverlay* SlotOverlay = Tree->ConstructWidget<UOverlay>(
				UOverlay::StaticClass(),
				*FString::Printf(TEXT("%s_Overlay_%d"), *Prefix, Index));
			SlotContent->SetContent(SlotOverlay);

			if (UTexture2D* Icon = Stack.Resource->Icon.LoadSynchronous())
			{
				UImage* IconImage = Tree->ConstructWidget<UImage>(
					UImage::StaticClass(),
					*FString::Printf(TEXT("%s_Icon_%d"), *Prefix, Index));
				IconImage->SetBrushFromTexture(Icon, false);
				if (UOverlaySlot* IconSlot = SlotOverlay->AddChildToOverlay(IconImage))
				{
					IconSlot->SetHorizontalAlignment(HAlign_Fill);
					IconSlot->SetVerticalAlignment(VAlign_Fill);
					IconSlot->SetPadding(bShowConsume
						? FMargin(6.f, 4.f, 6.f, 30.f)
						: FMargin(6.f, 6.f, 6.f, 14.f));
				}
			}
			else
			{
				UTextBlock* NameText = MakeText(
					Tree,
					*FString::Printf(TEXT("%s_Name_%d"), *Prefix, Index),
					Label,
					11,
					FLinearColor(0.86f, 0.86f, 0.8f));
				NameText->SetAutoWrapText(true);
				NameText->SetJustification(ETextJustify::Center);
				if (UOverlaySlot* NameSlot = SlotOverlay->AddChildToOverlay(NameText))
				{
					NameSlot->SetHorizontalAlignment(HAlign_Fill);
					NameSlot->SetVerticalAlignment(VAlign_Center);
					NameSlot->SetPadding(FMargin(2.f, 2.f, 2.f, 14.f));
				}
			}

			UTextBlock* CountText = MakeText(
				Tree,
				*FString::Printf(TEXT("%s_Count_%d"), *Prefix, Index),
				FString::Printf(TEXT("x%d"), Stack.Quantity),
				11,
				FLinearColor(0.78f, 0.9f, 0.55f));
			if (UOverlaySlot* CountSlot = SlotOverlay->AddChildToOverlay(CountText))
			{
				CountSlot->SetHorizontalAlignment(HAlign_Right);
				CountSlot->SetVerticalAlignment(bShowConsume ? VAlign_Top : VAlign_Bottom);
			}

			if (bShowConsume)
			{
				UInventoryConsumeButton* ConsumeButton = Tree->ConstructWidget<UInventoryConsumeButton>(
					UInventoryConsumeButton::StaticClass(),
					*FString::Printf(TEXT("%s_Consume_%d"), *Prefix, Index));
				ConsumeButton->Configure(Stack.Resource, this);
				ConsumeButton->SetBackgroundColor(FLinearColor(0.35f, 0.55f, 0.22f, 1.f));

				UTextBlock* ConsumeLabel = MakeText(
					Tree,
					*FString::Printf(TEXT("%s_ConsumeLabel_%d"), *Prefix, Index),
					TEXT("Consume"),
					9,
					FLinearColor::White);
				ConsumeLabel->SetJustification(ETextJustify::Center);
				ConsumeButton->SetContent(ConsumeLabel);

				if (UOverlaySlot* ConsumeSlot = SlotRoot->AddChildToOverlay(ConsumeButton))
				{
					ConsumeSlot->SetHorizontalAlignment(HAlign_Fill);
					ConsumeSlot->SetVerticalAlignment(VAlign_Bottom);
					ConsumeSlot->SetPadding(FMargin(4.f, 0.f, 4.f, 4.f));
				}
			}
		}

		Grid->AddChildToUniformGrid(SlotSizeBox, Row, Column);
	}
}

void UInventorySlotButton::Configure(UResourceDefinition* InResource, UPlayerInventoryWidget* InOwner, bool bInWithdraw)
{
	Resource = InResource;
	OwnerWidget = InOwner;
	bWithdraw = bInWithdraw;
	OnClicked.AddUniqueDynamic(this, &UInventorySlotButton::HandleClicked);
}

void UInventorySlotButton::HandleClicked()
{
	if (!OwnerWidget || !Resource)
	{
		return;
	}

	if (bWithdraw)
	{
		OwnerWidget->WithdrawResource(Resource);
		return;
	}

	OwnerWidget->DepositResource(Resource);
}

void UInventoryConsumeButton::Configure(UResourceDefinition* InResource, UPlayerInventoryWidget* InOwner)
{
	Resource = InResource;
	OwnerWidget = InOwner;
	OnClicked.AddUniqueDynamic(this, &UInventoryConsumeButton::HandleClicked);
}

void UInventoryConsumeButton::HandleClicked()
{
	if (OwnerWidget && Resource)
	{
		OwnerWidget->ConsumeResource(Resource);
	}
}
