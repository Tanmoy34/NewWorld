#pragma once

#include "CoreMinimal.h"
#include "Economy/Resources/OutputBuildings/OutputBuilding.h"
#include "TreeOutputBuilding.generated.h"

/**
 * Output building that drops Piles Per Extract wood piles when the player cuts it down.
 * The tree stays gone until it regrows. The player collects the piles.
 *
 * Assign resource asset DA_Wood (ResourceId Wood, bIsConsumable false).
 * Mesh stays editable on this class.
 */
UCLASS(DisplayName = "Tree Output Building")
class CIVSIM_API ATreeOutputBuilding : public AOutputBuilding
{
	GENERATED_BODY()

public:
	ATreeOutputBuilding();
};
