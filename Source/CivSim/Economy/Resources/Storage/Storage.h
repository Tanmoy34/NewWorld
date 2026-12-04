#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Storage.generated.h"

class UInventoryComponent;
class UStaticMeshComponent;

/** A world storage actor that holds resources and reacts to player interaction. */
UCLASS()
class CIVSIM_API AStorage : public AActor
{
	GENERATED_BODY()

public:
	AStorage();

	/** Called when a player interacts with this storage. Prints to screen for now. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Storage")
	void Interact(AActor* Interactor);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Storage")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Storage")
	TObjectPtr<UInventoryComponent> Inventory;
};