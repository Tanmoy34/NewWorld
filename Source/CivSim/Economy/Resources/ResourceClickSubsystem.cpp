#include "ResourceClickSubsystem.h"

#include "CivSim.h"
#include "Components/InputComponent.h"
#include "Economy/Resources/InventoryComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Economy/Resources/OutputBuildings/OutputBuilding.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "Economy/Resources/ResourceNode.h"
#include "Economy/Resources/Storage/Storage.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

void UResourceClickSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!InWorld.IsGameWorld())
	{
		return;
	}

	TryBindClick();
}

void UResourceClickSubsystem::TryBindClick()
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
	if (!PlayerController || !PlayerController->InputComponent)
	{
		if (++BindAttempts >= MaxBindAttempts)
		{
			UE_LOG(LogCivSim, Warning, TEXT("ResourceClickSubsystem could not bind right click."));
			return;
		}

		World->GetTimerManager().SetTimer(
			BindRetryHandle,
			this,
			&UResourceClickSubsystem::TryBindClick,
			BindRetryInterval,
			false);
		return;
	}

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerController->InputComponent))
	{
		// Preferred: dedicated interact action (map Right Mouse Button in IMC_Default).
		if (UInputAction* InteractAction = LoadObject<UInputAction>(
			nullptr,
			TEXT("/Game/TopDown/Input/Actions/IA_Interact.IA_Interact")))
		{
			EnhancedInput->BindAction(
				InteractAction,
				ETriggerEvent::Started,
				this,
				&UResourceClickSubsystem::HandleInteractClick);
		}
	}

	// Fallback so gather works even before IA_Interact exists in Content.
	PlayerController->InputComponent->BindKey(
		EKeys::RightMouseButton,
		IE_Pressed,
		this,
		&UResourceClickSubsystem::HandleInteractClick);
	bBound = true;
}

bool UResourceClickSubsystem::IsInInteractReach(const AActor* Pawn, const AActor* Target) const
{
	if (!Pawn || !Target)
	{
		return false;
	}

	const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), Target->GetActorLocation());
	return DistSq <= FMath::Square(InteractReach);
}

void UResourceClickSubsystem::HandleInteractClick()
{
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

	APawn* Pawn = PlayerController->GetPawn();
	if (!Pawn)
	{
		return;
	}

	FHitResult Hit;
	if (!PlayerController->GetHitResultUnderCursor(ECC_Visibility, false, Hit) || !Hit.GetActor())
	{
		return;
	}

	if (!IsInInteractReach(Pawn, Hit.GetActor()))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Yellow, TEXT("Too far"));
		}
		return;
	}

	if (AStorage* Storage = Cast<AStorage>(Hit.GetActor()))
	{
		if (LastHandledFrame == GFrameCounter)
		{
			return;
		}
		LastHandledFrame = GFrameCounter;
		Storage->Interact(Pawn);
		return;
	}

	if (AOutputBuilding* Building = Cast<AOutputBuilding>(Hit.GetActor()))
	{
		if (LastHandledFrame == GFrameCounter)
		{
			return;
		}
		LastHandledFrame = GFrameCounter;

		if (Building->IsExtracted() || !IsValid(Building->GetResource()))
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Yellow, TEXT("Nothing to extract"));
			}
			return;
		}

		const int32 Dropped = Building->Extract();
		if (Dropped <= 0 || !GEngine)
		{
			return;
		}

		const FText ResourceName = Building->GetResource()->DisplayName;
		GEngine->AddOnScreenDebugMessage(
			-1,
			2.f,
			FColor::Green,
			FString::Printf(
				TEXT("Dropped %d %s piles"),
				Dropped,
				*ResourceName.ToString()));
		return;
	}

	AResourceNode* Node = Cast<AResourceNode>(Hit.GetActor());
	if (!Node || Node->IsDepleted() || !IsValid(Node->GetResource()))
	{
		return;
	}

	// Bound via Enhanced Input and raw RMB; only harvest once per frame.
	if (LastHandledFrame == GFrameCounter)
	{
		return;
	}
	LastHandledFrame = GFrameCounter;

	UInventoryComponent* Inventory = Pawn->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		UE_LOG(LogCivSim, Warning, TEXT("Resource click: player pawn has no InventoryComponent."));
		return;
	}

	if (Inventory->GetAddableQuantity(Node->GetResource(), 1) <= 0)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.f,
				FColor::Red,
				TEXT("Inventory full"));
		}
		return;
	}

	const int32 Yielded = Node->Harvest(Inventory);
	if (Yielded <= 0 || !GEngine)
	{
		return;
	}

	const FText ResourceName = Node->GetResource()->DisplayName;
	GEngine->AddOnScreenDebugMessage(
		-1,
		2.f,
		FColor::Green,
		FString::Printf(
			TEXT("Collected %d %s"),
			Yielded,
			*ResourceName.ToString()));
}
