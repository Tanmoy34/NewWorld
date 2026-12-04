#include "ResourceDefinition.h"

FPrimaryAssetId UResourceDefinition::GetPrimaryAssetId() const
{
	const FName AssetId = ResourceId.IsNone() ? GetFName() : ResourceId;
	return FPrimaryAssetId(TEXT("Resource"), AssetId);
}