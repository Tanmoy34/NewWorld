#pragma once

#include "CoreMinimal.h"
#include "Economy/Resources/OutputBuildings/OutputBuilding.h"
#include "CoalMineOutputBuilding.generated.h"

/**
 * Output building that stays in the world. Each click drops Piles Per Extract
 * coal piles until the stock is gone. The player collects the piles.
 *
 * Assign resource asset DA_Coal (ResourceId Coal, bIsConsumable false).
 * Mesh stays editable on this class.
 */
UCLASS(DisplayName = "Coal Mine Output Building")
class CIVSIM_API ACoalMineOutputBuilding : public AOutputBuilding
{
	GENERATED_BODY()

public:
	ACoalMineOutputBuilding();
};
