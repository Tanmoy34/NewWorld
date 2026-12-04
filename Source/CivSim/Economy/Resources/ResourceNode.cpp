#include "ResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Economy/Resources/InventoryComponent.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"

AResourceNode::AResourceNode()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
}

void AResourceNode::BeginPlay()
{
	Super::BeginPlay();

	RemainingAmount = FMath::Max(1, TotalAmount);

	// Pull the display mesh from the resource definition when the
	// node has not been given an explicit mesh in the editor.
	if (MeshComponent && !MeshComponent->GetStaticMesh() && IsValid(Resource))
	{
		if (UStaticMesh* LoadedMesh = Resource->WorldMesh.LoadSynchronous())
		{
			MeshComponent->SetStaticMesh(LoadedMesh);
		}
	}

	UpdateVisualState();
}

int32 AResourceNode::Harvest(UInventoryComponent* TargetInventory)
{
	if (IsDepleted() || !IsValid(Resource))
	{
		return 0;
	}

	int32 YieldedAmount = FMath::Min(YieldPerHarvest, RemainingAmount);

	// If depositing, accept only what the inventory can actually hold.
	if (IsValid(TargetInventory))
	{
		YieldedAmount = TargetInventory->AddResource(Resource, YieldedAmount);
	}

	if (YieldedAmount <= 0)
	{
		return 0;
	}

	RemainingAmount -= YieldedAmount;

	OnHarvested.Broadcast(YieldedAmount, RemainingAmount);
	UpdateVisualState();

	if (RemainingAmount <= 0)
	{
		Deplete();
	}

	return YieldedAmount;
}

void AResourceNode::Deplete()
{
	OnDepleted.Broadcast();

	if (bCanRegrow)
	{
		GetWorldTimerManager().SetTimer(
			RegrowTimerHandle,
			this,
			&AResourceNode::Regrow,
			FMath::Max(0.01f, RegrowDelay),
			false);
	}
}

void AResourceNode::Regrow()
{
	RemainingAmount = FMath::Max(1, TotalAmount);
	OnRegrown.Broadcast();
	UpdateVisualState();
}