#include "Component/Survival/SurvivalComponent.h"

#include "Economy/Resources/InventoryComponent.h"
#include "Economy/Resources/ResourceDefinition.h"
#include "GameFramework/Actor.h"

USurvivalComponent::USurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
}

void USurvivalComponent::BeginPlay()
{
	Super::BeginPlay();

	// New-game starting needs. The player Blueprint may still have the old 100s saved.
	Health = 20.f;
	Food = 30.f;
	Water = 50.f;
	Comfort = 0.f;
	ComfortState = EComfortState::Cold;

	OnSurvivalChanged.Broadcast();
}

void USurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsAlive())
	{
		return;
	}

	const float PreviousHealth = Health;
	const float PreviousFood = Food;
	const float PreviousWater = Water;
	const float PreviousComfort = Comfort;

	ApplyNeeds(DeltaTime);
	BroadcastIfChanged(PreviousHealth, PreviousFood, PreviousWater, PreviousComfort);

	if (PreviousHealth > 0.f && Health <= 0.f)
	{
		Health = 0.f;
		OnDeath.Broadcast();
	}
}

void USurvivalComponent::Eat(float Amount)
{
	if (!IsAlive() || Amount <= 0.f)
	{
		return;
	}

	const float Previous = Food;
	Food = ClampNeed(Food + Amount);
	if (!FMath::IsNearlyEqual(Previous, Food))
	{
		OnSurvivalChanged.Broadcast();
	}
}

void USurvivalComponent::Drink(float Amount)
{
	if (!IsAlive() || Amount <= 0.f)
	{
		return;
	}

	const float Previous = Water;
	Water = ClampNeed(Water + Amount);
	if (!FMath::IsNearlyEqual(Previous, Water))
	{
		OnSurvivalChanged.Broadcast();
	}
}

bool USurvivalComponent::ConsumeFoodFromInventory()
{
	UInventoryComponent* Inventory = GetOwner() ? GetOwner()->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory || !FoodItem || !Inventory->HasResource(FoodItem, 1))
	{
		return false;
	}

	if (Inventory->RemoveResource(FoodItem, 1) <= 0)
	{
		return false;
	}

	Eat(FoodPerItem);
	return true;
}

bool USurvivalComponent::ConsumeWaterFromInventory()
{
	UInventoryComponent* Inventory = GetOwner() ? GetOwner()->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory || !WaterItem || !Inventory->HasResource(WaterItem, 1))
	{
		return false;
	}

	if (Inventory->RemoveResource(WaterItem, 1) <= 0)
	{
		return false;
	}

	Drink(WaterPerItem);
	return true;
}

void USurvivalComponent::SetAmbientTemperature(float Celsius)
{
	AmbientTemperature = Celsius;
}

void USurvivalComponent::SetSleeping(bool bSleeping)
{
	bIsSleeping = bSleeping;
}

void USurvivalComponent::SetDressed(bool bDressed)
{
	bIsDressed = bDressed;
}

float USurvivalComponent::ClampNeed(float Value) const
{
	return FMath::Clamp(Value, 0.f, 100.f);
}

void USurvivalComponent::ApplyNeeds(float DeltaTime)
{
	Food = ClampNeed(Food - FoodDecayPerSecond * DeltaTime);
	Water = ClampNeed(Water - WaterDecayPerSecond * DeltaTime);

	if (const AActor* Owner = GetOwner())
	{
		const bool bMoving = Owner->GetVelocity().SizeSquared() > FMath::Square(15.f);
		if (bMoving)
		{
			Food = ClampNeed(Food - MoveFoodPerSecond * DeltaTime);
			Water = ClampNeed(Water - MoveWaterPerSecond * DeltaTime);
		}
	}

	const float TemperatureError = AmbientTemperature - IdealTemperature;
	const float AbsError = FMath::Abs(TemperatureError);

	ComfortState = EComfortState::Comfortable;
	if (AbsError > ComfortableRange)
	{
		ComfortState = TemperatureError < 0.f ? EComfortState::Cold : EComfortState::Hot;
	}

	const float Excess = FMath::Max(0.f, AbsError - ComfortableRange);
	const float WeatherComfort = 100.f * (1.f - FMath::Clamp(Excess / SevereTemperatureDelta, 0.f, 1.f));

	// Food rises only from Eat. Water rises only from Drink.
	// Comfort rises while sleeping, or fed and watered, or dressed.
	// Water below 40 pulls comfort down and blocks that rise.
	if (Water < ComfortDropBelowWater)
	{
		Comfort = ClampNeed(Comfort - ComfortThirstDrainPerSecond * DeltaTime);
	}
	else if (CanRecoverComfort())
	{
		Comfort = FMath::FInterpConstantTo(Comfort, 100.f, DeltaTime, ComfortAdjustPerSecond);
	}
	else if (WeatherComfort < Comfort)
	{
		Comfort = FMath::FInterpConstantTo(Comfort, WeatherComfort, DeltaTime, ComfortAdjustPerSecond);
	}
	Comfort = ClampNeed(Comfort);

	if (CanRecoverHealth())
	{
		Health = ClampNeed(Health + HealthRecoveryPerSecond * DeltaTime);
		Food = ClampNeed(Food - FoodCostWhileHealingPerSecond * DeltaTime);
		Water = ClampNeed(Water - WaterCostWhileHealingPerSecond * DeltaTime);
		return;
	}

	float Damage = 0.f;
	if (Food <= 0.f)
	{
		Damage += StarvationDamagePerSecond;
	}
	if (Water <= 0.f)
	{
		Damage += DehydrationDamagePerSecond;
	}

	// Comfort starts at 0 and can only rise while sleeping and dressed.
	// Those are not built yet, so low comfort must not drain health.

	if (Damage > 0.f)
	{
		Health = ClampNeed(Health - Damage * DeltaTime);
	}
}

bool USurvivalComponent::CanRecoverHealth() const
{
	return Food > HealthRecoverMinFood
		&& Water > HealthRecoverMinWater
		&& Comfort > HealthRecoverMinComfort;
}

bool USurvivalComponent::CanRecoverComfort() const
{
	const bool bFedAndWatered = Food > ComfortRecoverMinFood && Water >= ComfortRecoverMinWater;
	return bIsSleeping || bFedAndWatered || bIsDressed;
}

void USurvivalComponent::BroadcastIfChanged(float PreviousHealth, float PreviousFood, float PreviousWater, float PreviousComfort)
{
	const bool bChanged =
		!FMath::IsNearlyEqual(PreviousHealth, Health) ||
		!FMath::IsNearlyEqual(PreviousFood, Food) ||
		!FMath::IsNearlyEqual(PreviousWater, Water) ||
		!FMath::IsNearlyEqual(PreviousComfort, Comfort);

	if (bChanged)
	{
		OnSurvivalChanged.Broadcast();
	}
}