#include "ResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Economy/Resources/InventoryComponent.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "Component/Survival/SurvivalComponent.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"

AResourceNode::AResourceNode()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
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

	if (bIsConsumable)
	{
		AActor* Harvester = IsValid(TargetInventory) ? TargetInventory->GetOwner() : nullptr;
		USurvivalComponent* Survival = Harvester ? Harvester->FindComponentByClass<USurvivalComponent>() : nullptr;
		if (!Survival)
		{
			return 0;
		}

		Resource->ApplyConsumption(Survival, YieldedAmount);
	}
	else if (IsValid(TargetInventory))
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

void AResourceNode::UpdateVisualState_Implementation()
{
	if (!MeshComponent)
	{
		return;
	}

	const bool bAvailable = !IsDepleted();
	MeshComponent->SetVisibility(bAvailable, true);
	MeshComponent->SetHiddenInGame(!bAvailable);
	MeshComponent->SetCollisionEnabled(
		bAvailable ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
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