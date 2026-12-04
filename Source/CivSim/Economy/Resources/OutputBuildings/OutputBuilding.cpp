#include "OutputBuilding.h"

#include "Components/StaticMeshComponent.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "Economy/Resources/ResourceNode.h"
#include "Engine/World.h"
#include "TimerManager.h"

AOutputBuilding::AOutputBuilding()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AOutputBuilding::BeginPlay()
{
	Super::BeginPlay();
	RemainingStock = FMath::Max(1, TotalAmount);
}

int32 AOutputBuilding::Extract()
{
	if (bIsCutDown || RemainingStock <= 0 || !IsValid(Resource))
	{
		return 0;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}

	const int32 PileSize = FMath::Max(1, UnitsPerNode);
	const int32 RequestedPiles = FMath::Max(1, PilesPerExtract);
	const int32 ToDrop = FMath::Min(RemainingStock, RequestedPiles * PileSize);
	const int32 PileCount = FMath::DivideAndRoundUp(ToDrop, PileSize);
	int32 RemainingToSpawn = ToDrop;
	int32 SpawnedUnits = 0;
	int32 SpawnedCount = 0;

	for (int32 Index = 0; Index < PileCount && RemainingToSpawn > 0; ++Index)
	{
		const int32 Amount = FMath::Min(PileSize, RemainingToSpawn);
		const int32 PileIndex = NextPileIndex + Index;
		const FTransform SpawnTransform(FRotator::ZeroRotator, GetPileLocation(PileIndex));

		// No owner: hiding the building must not hide the piles.
		AExtractedResourceNode* Pile = World->SpawnActorDeferred<AExtractedResourceNode>(
			AExtractedResourceNode::StaticClass(),
			SpawnTransform,
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Pile)
		{
			continue;
		}

		Pile->InitializeAsExtractedPile(Resource, Amount);
		Pile->FinishSpawning(SpawnTransform);
		RemainingToSpawn -= Amount;
		SpawnedUnits += Amount;
		++SpawnedCount;
	}

	if (SpawnedCount <= 0)
	{
		return 0;
	}

	NextPileIndex += SpawnedCount;
	RemainingStock = FMath::Max(0, RemainingStock - SpawnedUnits);

	if (RemainingStock <= 0 && bHideAfterExtract)
	{
		bIsCutDown = true;
		SetExtractedVisual(true);

		if (bCanRegrow)
		{
			GetWorldTimerManager().SetTimer(
				RegrowTimerHandle,
				this,
				&AOutputBuilding::Regrow,
				FMath::Max(0.01f, RegrowDelay),
				false);
		}
	}

	return SpawnedCount;
}

FVector AOutputBuilding::GetPileLocation(int32 PileIndex) const
{
	const float Angle = static_cast<float>(PileIndex) * (PI / 4.f);
	const float Radius = 180.f + static_cast<float>(PileIndex / 8) * 80.f;
	const FVector Desired = GetActorLocation() + FVector(
		FMath::Cos(Angle) * Radius,
		FMath::Sin(Angle) * Radius,
		0.f);

	UWorld* World = GetWorld();
	if (!World)
	{
		return Desired + FVector(0.f, 0.f, 15.f);
	}

	FHitResult GroundHit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OutputBuildingPile), false, this);
	const FVector TraceStart = Desired + FVector(0.f, 0.f, 400.f);
	const FVector TraceEnd = Desired - FVector(0.f, 0.f, 4000.f);
	if (World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_WorldStatic, Params))
	{
		return GroundHit.ImpactPoint + FVector(0.f, 0.f, 15.f);
	}

	return Desired + FVector(0.f, 0.f, 15.f);
}

void AOutputBuilding::SetExtractedVisual(bool bExtracted)
{
	SetActorHiddenInGame(bExtracted);
	SetActorEnableCollision(!bExtracted);

	if (!MeshComponent)
	{
		return;
	}

	MeshComponent->SetVisibility(!bExtracted, true);
	MeshComponent->SetHiddenInGame(bExtracted);
	MeshComponent->SetCollisionEnabled(
		bExtracted ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}

void AOutputBuilding::Regrow()
{
	RemainingStock = FMath::Max(1, TotalAmount);
	NextPileIndex = 0;
	bIsCutDown = false;
	SetExtractedVisual(false);
}
