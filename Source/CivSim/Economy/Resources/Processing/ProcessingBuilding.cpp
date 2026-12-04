#include "ProcessingBuilding.h"

#include "Economy/Resources/InventoryComponent.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "Engine/World.h"
#include "TimerManager.h"

AProcessingBuilding::AProcessingBuilding()
{
	PrimaryActorTick.bCanEverTick = false;

	if (Inventory)
	{
		Inventory->SetMaxWeight(40.f);
	}
}

void AProcessingBuilding::BeginPlay()
{
	Super::BeginPlay();

	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(
			this,
			&AProcessingBuilding::HandleInventoryChanged);
	}

	TryStartJob();
}

void AProcessingBuilding::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(
			this,
			&AProcessingBuilding::HandleInventoryChanged);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ProcessTimerHandle);
	}

	bIsProcessing = false;
	Super::EndPlay(EndPlayReason);
}

void AProcessingBuilding::HandleInventoryChanged(
	UResourceDefinition* /*Resource*/,
	int32 /*PreviousQuantity*/,
	int32 /*NewQuantity*/)
{
	TryStartJob();
}

bool AProcessingBuilding::OutputFitsAfterRemovingInput(
	const UResourceDefinition* InputResource,
	int32 InputAmount,
	const UResourceDefinition* OutputResource,
	int32 OutputAmount) const
{
	if (!Inventory)
	{
		return false;
	}

	const float MaxWeight = Inventory->GetMaxWeight();
	if (MaxWeight <= 0.f)
	{
		return true;
	}

	const float WeightFreed = InputAmount * InputResource->UnitWeight;
	const float WeightNeeded = OutputAmount * OutputResource->UnitWeight;
	const float FreeAfterRemoval =
		(MaxWeight - Inventory->GetCurrentWeight()) + WeightFreed;

	return WeightNeeded <= FreeAfterRemoval;
}

void AProcessingBuilding::DeliverPendingOutput()
{
	if (PendingOutput <= 0 || !Inventory || !IsValid(PendingOutputResource))
	{
		return;
	}

	const int32 Accepted = Inventory->AddResource(PendingOutputResource, PendingOutput);
	PendingOutput = FMath::Max(0, PendingOutput - Accepted);
	if (PendingOutput <= 0)
	{
		PendingOutput = 0;
		PendingOutputResource = nullptr;
	}
}

void AProcessingBuilding::TryStartJob()
{
	if (bIsProcessing || bBlockJobStart)
	{
		return;
	}

	bBlockJobStart = true;
	DeliverPendingOutput();

	if (PendingOutput > 0 || !Inventory || !IsValid(Recipe))
	{
		bBlockJobStart = false;
		return;
	}

	UResourceDefinition* InputResource = Recipe->InputResource;
	UResourceDefinition* OutputResource = Recipe->OutputResource;
	const int32 InputAmount = Recipe->InputAmount;
	const int32 OutputAmount = Recipe->OutputAmount;

	if (!IsValid(InputResource) ||
		!IsValid(OutputResource) ||
		InputAmount < 1 ||
		OutputAmount < 1 ||
		!Inventory->HasResource(InputResource, InputAmount) ||
		!OutputFitsAfterRemovingInput(InputResource, InputAmount, OutputResource, OutputAmount))
	{
		bBlockJobStart = false;
		return;
	}

	// Block the inventory delegate before the remove, so it cannot start another job.
	bIsProcessing = true;
	const int32 Removed = Inventory->RemoveResource(InputResource, InputAmount);
	if (Removed < InputAmount)
	{
		if (Removed > 0)
		{
			Inventory->AddResource(InputResource, Removed);
		}

		bIsProcessing = false;
		bBlockJobStart = false;
		return;
	}

	JobOutputResource = OutputResource;
	JobOutputAmount = OutputAmount;

	UWorld* World = GetWorld();
	if (!World)
	{
		Inventory->AddResource(InputResource, Removed);
		JobOutputResource = nullptr;
		JobOutputAmount = 0;
		bIsProcessing = false;
		bBlockJobStart = false;
		return;
	}

	World->GetTimerManager().SetTimer(
		ProcessTimerHandle,
		this,
		&AProcessingBuilding::FinishJob,
		FMath::Max(0.01f, Recipe->ProcessSeconds),
		false);

	bBlockJobStart = false;
}

void AProcessingBuilding::FinishJob()
{
	bIsProcessing = false;

	UResourceDefinition* OutputResource = JobOutputResource;
	const int32 OutputAmount = JobOutputAmount;
	JobOutputResource = nullptr;
	JobOutputAmount = 0;

	// Hold job starts until the unpaid remainder is recorded. The inventory
	// delegate would otherwise consume more input before PendingOutput is set.
	bBlockJobStart = true;

	if (Inventory && IsValid(OutputResource) && OutputAmount > 0)
	{
		const int32 Accepted = Inventory->AddResource(OutputResource, OutputAmount);
		const int32 Remainder = OutputAmount - Accepted;
		if (Remainder > 0)
		{
			PendingOutput += Remainder;
			PendingOutputResource = OutputResource;
		}
	}

	DeliverPendingOutput();
	bBlockJobStart = false;
	TryStartJob();
}
