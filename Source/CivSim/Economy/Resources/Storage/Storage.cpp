#include "Storage.h"

#include "Components/StaticMeshComponent.h"
#include "Economy/Resources/InventoryComponent.h"
#include "Engine/Engine.h"

AStorage::AStorage()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);

	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));
}

void AStorage::Interact(AActor* Interactor)
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			3.f,
			FColor::Green,
			FString::Printf(TEXT("Player interacted with storage: %s"), *GetName()));
	}
}