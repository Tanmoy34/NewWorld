#include "Storage.h"

#include "Components/StaticMeshComponent.h"
#include "Economy/Resources/InventoryComponent.h"
#include "UI/Map/Inventory/PlayerInventorySubsystem.h"

AStorage::AStorage()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);

	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));
	Inventory->SetMaxWeight(200.f);

	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AStorage::Interact(AActor* Interactor)
{
	UWorld* World = GetWorld();
	if (!World || !Inventory)
	{
		return;
	}

	if (UPlayerInventorySubsystem* InventoryScreen = World->GetSubsystem<UPlayerInventorySubsystem>())
	{
		InventoryScreen->OpenStorage(Inventory);
	}
}