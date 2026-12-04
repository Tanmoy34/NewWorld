#pragma once

#include "CoreMinimal.h"
#include "Economy/Resources/OutputBuildings/OutputBuilding.h"
#include "IronMineOutputBuilding.generated.h"

/**
 * Output building that stays in the world. Each click drops Piles Per Extract
 * iron ore piles until the stock is gone. The player collects the piles.
 *
 * Assign resource asset DA_IronOre (ResourceId IronOre, bIsConsumable false).
 * Mesh stays editable on this class.
 */
UCLASS(DisplayName = "Iron Mine Output Building")
class CIVSIM_API AIronMineOutputBuilding : public AOutputBuilding
{
	GENERATED_BODY()

public:
	AIronMineOutputBuilding();
};
