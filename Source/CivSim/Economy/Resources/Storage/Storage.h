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

	/** Opens this storage so the player can move items into it. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Storage")
	void Interact(AActor* Interactor);

	UFUNCTION(BlueprintPure, Category = "CivSim|Storage")
	UInventoryComponent* GetInventory() const { return Inventory; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Storage")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Storage")
	TObjectPtr<UInventoryComponent> Inventory;
};