#include "TreeOutputBuilding.h"

ATreeOutputBuilding::ATreeOutputBuilding()
{
	TotalAmount = 30;
	UnitsPerNode = 10;
	PilesPerExtract = 3;
	bHideAfterExtract = true;
	bCanRegrow = true;
	RegrowDelay = 60.f;
}
