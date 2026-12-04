#include "ProcessingRecipe.h"

FPrimaryAssetId UProcessingRecipe::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ProcessingRecipe"), GetFName());
}
