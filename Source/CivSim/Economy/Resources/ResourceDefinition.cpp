#include "ResourceDefinition.h"

#include "Component/Survival/SurvivalComponent.h"

void UResourceDefinition::ApplyConsumption(USurvivalComponent* Survival, int32 Units) const
{
	if (!Survival || Units <= 0)
	{
		return;
	}

	if (FoodPerUnit > 0.f)
	{
		Survival->Eat(FoodPerUnit * Units);
	}

	if (WaterPerUnit > 0.f)
	{
		Survival->Drink(WaterPerUnit * Units);
	}
}

FPrimaryAssetId UResourceDefinition::GetPrimaryAssetId() const
{
	const FName AssetId = ResourceId.IsNone() ? GetFName() : ResourceId;
	return FPrimaryAssetId(TEXT("Resource"), AssetId);
}