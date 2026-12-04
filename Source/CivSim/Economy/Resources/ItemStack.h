#pragma once

#include "CoreMinimal.h"
#include "ResourceDefinition.h"
#include "ItemStack.generated.h"

/** A quantity of one resource inside an inventory. */
USTRUCT(BlueprintType)
struct CIVSIM_API FItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item Stack")
	TObjectPtr<UResourceDefinition> Resource = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item Stack",
		meta = (ClampMin = "0"))
	int32 Quantity = 0;

	FItemStack() = default;

	FItemStack(UResourceDefinition* InResource, int32 InQuantity)
		: Resource(InResource)
		, Quantity(FMath::Max(0, InQuantity))
	{
	}

	bool IsEmpty() const
	{
		return !IsValid(Resource) || Quantity <= 0;
	}
};