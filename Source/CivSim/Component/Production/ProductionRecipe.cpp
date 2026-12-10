#include "Component/Production/ProductionRecipe.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "CivSimProductionRecipe"

namespace ProductionRecipePrivate
{
	/** Drops null / zero rows and merges duplicate resources into one summed row. */
	TArray<FInventoryItemStack> Sanitize(const TArray<FInventoryItemStack>& Source)
	{
		TArray<FInventoryItemStack> Result;
		Result.Reserve(Source.Num());

		for (const FInventoryItemStack& Stack : Source)
		{
			if (Stack.IsEmpty())
			{
				continue;
			}

			if (FInventoryItemStack* Existing = Result.FindByPredicate(
				[&Stack](const FInventoryItemStack& Other) { return Other.Resource == Stack.Resource; }))
			{
				Existing->Quantity += Stack.Quantity;
			}
			else
			{
				Result.Add(FInventoryItemStack(Stack.Resource, Stack.Quantity));
			}
		}

		return Result;
	}

	int32 QuantityOf(const TArray<FInventoryItemStack>& Stacks, const UDataAsset* Resource)
	{
		if (!IsValid(Resource))
		{
			return 0;
		}

		int32 Total = 0;
		for (const FInventoryItemStack& Stack : Stacks)
		{
			if (!Stack.IsEmpty() && Stack.Resource == Resource)
			{
				Total += Stack.Quantity;
			}
		}
		return Total;
	}
}

FPrimaryAssetId UProductionRecipe::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ProductionRecipe"), GetFName());
}

FName UProductionRecipe::GetEffectiveRecipeId() const
{
	return RecipeId.IsNone() ? GetFName() : RecipeId;
}

bool UProductionRecipe::IsRecipeValid() const
{
	return CraftDuration > 0.f
		&& GetValidInputs().Num() > 0
		&& GetValidOutputs().Num() > 0;
}

TArray<FInventoryItemStack> UProductionRecipe::GetValidInputs() const
{
	return ProductionRecipePrivate::Sanitize(Inputs);
}

TArray<FInventoryItemStack> UProductionRecipe::GetValidOutputs() const
{
	return ProductionRecipePrivate::Sanitize(Outputs);
}

bool UProductionRecipe::UsesInputResource(const UDataAsset* Resource) const
{
	return GetRequiredInputQuantity(Resource) > 0;
}

bool UProductionRecipe::ProducesOutputResource(const UDataAsset* Resource) const
{
	return GetOutputQuantity(Resource) > 0;
}

int32 UProductionRecipe::GetRequiredInputQuantity(const UDataAsset* Resource) const
{
	return ProductionRecipePrivate::QuantityOf(Inputs, Resource);
}

int32 UProductionRecipe::GetOutputQuantity(const UDataAsset* Resource) const
{
	return ProductionRecipePrivate::QuantityOf(Outputs, Resource);
}

UObject* UProductionRecipe::GetTypedStackResource(
	const FInventoryItemStack& Stack,
	TSubclassOf<UDataAsset> ResourceClass,
	int32& Quantity)
{
	Quantity = Stack.Quantity;

	if (!IsValid(Stack.Resource))
	{
		return nullptr;
	}

	if (ResourceClass && !Stack.Resource->IsA(ResourceClass))
	{
		return nullptr;
	}

	return Stack.Resource;
}

#if WITH_EDITOR
void UProductionRecipe::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	CraftDuration = FMath::Max(CraftDuration, 0.1f);

	auto ClampQuantities = [](TArray<FInventoryItemStack>& Stacks)
	{
		for (FInventoryItemStack& Stack : Stacks)
		{
			Stack.Quantity = FMath::Max(0, Stack.Quantity);
		}
	};

	ClampQuantities(Inputs);
	ClampQuantities(Outputs);
}

EDataValidationResult UProductionRecipe::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (GetValidInputs().Num() == 0)
	{
		Context.AddWarning(LOCTEXT("NoInputs",
			"Production Recipe has no valid Inputs. Add at least one row with a Resource and Quantity > 0."));
		Result = EDataValidationResult::Invalid;
	}

	if (GetValidOutputs().Num() == 0)
	{
		Context.AddWarning(LOCTEXT("NoOutputs",
			"Production Recipe has no valid Outputs. Add at least one row with a Resource and Quantity > 0."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
