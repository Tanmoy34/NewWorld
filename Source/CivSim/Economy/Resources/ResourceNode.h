#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ResourceNode.generated.h"

class UResourceDefinition;
class UStaticMesh;
class UStaticMeshComponent;
class UInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FResourceNodeHarvestedSignature,
	int32, YieldedAmount,
	int32, RemainingAmount);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FResourceNodeDepletedSignature);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FResourceNodeRegrownSignature);

/**
 * Loose resource lying in the world. Right-click collects it into an
 * inventory, or feeds survival when bIsConsumable is set.
 *
 * Trees, mines, and other output buildings are not this class. Extracting
 * one of those drops these nodes, and the player collects the drops.
 * Subclasses only carry different defaults. AExtractedResourceNode is the
 * pile an output building spawns.
 */
UCLASS(Abstract)
class CIVSIM_API AResourceNode : public AActor
{
	GENERATED_BODY()

public:
	AResourceNode();

	/**
	 * Harvests up to YieldPerHarvest units, optionally depositing them
	 * into the given inventory. Returns the amount actually yielded.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Resource Node")
	int32 Harvest(UInventoryComponent* TargetInventory);

	UFUNCTION(BlueprintPure, Category = "CivSim|Resource Node")
	bool IsDepleted() const { return RemainingAmount <= 0; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Resource Node")
	int32 GetRemainingAmount() const { return RemainingAmount; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Resource Node")
	UResourceDefinition* GetResource() const { return Resource; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Resource Node")
	bool IsConsumable() const { return bIsConsumable; }

	/**
	 * Configures a pile spawned by an output building. Call this before the
	 * pile begins play. One collect takes Amount. The pile does not regrow.
	 * Uses PileMesh, then the resource world mesh, then a visible fallback.
	 */
	void InitializeAsExtractedPile(UResourceDefinition* InResource, int32 Amount, UStaticMesh* PileMesh = nullptr);
	
	

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Resource Node")
	FResourceNodeHarvestedSignature OnHarvested;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Resource Node")
	FResourceNodeDepletedSignature OnDepleted;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Resource Node")
	FResourceNodeRegrownSignature OnRegrown;

protected:
	virtual void BeginPlay() override;

	/** The resource this node yields, for example Wood, Coal or Silver. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node")
	TObjectPtr<UResourceDefinition> Resource;

	/** Total units available before the node is depleted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node",
		meta = (ClampMin = "1"))
	int32 TotalAmount = 100;

	/** Units produced by a single Harvest call. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node",
		meta = (ClampMin = "1"))
	int32 YieldPerHarvest = 10;
	/** When true, harvesting feeds the harvester instead of filling an inventory. Amounts come from the resource. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node")
	bool bIsConsumable = false;

	/** When true, the node refills over time after being depleted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node|Regrow")
	bool bCanRegrow = false;

	/** Seconds after depletion before the node refills to full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node|Regrow",
		meta = (ClampMin = "0.0", EditCondition = "bCanRegrow"))
	float RegrowDelay = 60.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node")
	int32 RemainingAmount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Resource Node")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Hides the mesh once depleted and shows it again after a regrow. */
	UFUNCTION(BlueprintNativeEvent, Category = "CivSim|Resource Node")
	void UpdateVisualState();
	virtual void UpdateVisualState_Implementation();

private:
	void Deplete();
	void Regrow();

	FTimerHandle RegrowTimerHandle;
};

/** Loose pile dropped when an output building is extracted. */
UCLASS(DisplayName = "Extracted Resource Node")
class CIVSIM_API AExtractedResourceNode : public AResourceNode
{
	GENERATED_BODY()
};