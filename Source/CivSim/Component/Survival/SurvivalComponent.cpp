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

float USurvivalComponent::ClampNeed(float Value) const
{
	return FMath::Clamp(Value, 0.f, 100.f);
}

void USurvivalComponent::ApplyNeeds(float DeltaTime)
{
	Food = ClampNeed(Food - FoodDecayPerSecond * DeltaTime);
	Water = ClampNeed(Water - WaterDecayPerSecond * DeltaTime);

	const float TemperatureError = AmbientTemperature - IdealTemperature;
	const float AbsError = FMath::Abs(TemperatureError);

	ComfortState = EComfortState::Comfortable;
	if (AbsError > ComfortableRange)
	{
		ComfortState = TemperatureError < 0.f ? EComfortState::Cold : EComfortState::Hot;
	}

	const float Excess = FMath::Max(0.f, AbsError - ComfortableRange);
	const float TargetComfort = 100.f * (1.f - FMath::Clamp(Excess / SevereTemperatureDelta, 0.f, 1.f));
	Comfort = FMath::FInterpConstantTo(Comfort, TargetComfort, DeltaTime, ComfortAdjustPerSecond);
	Comfort = ClampNeed(Comfort);

	float Damage = 0.f;
	if (Food <= 0.f)
	{
		Damage += StarvationDamagePerSecond;
	}
	if (Water <= 0.f)
	{
		Damage += DehydrationDamagePerSecond;
	}
	if (Comfort <= ExposureComfortThreshold)
	{
		Damage += ExposureDamagePerSecond;
	}

	if (Damage > 0.f)
	{
		Health = ClampNeed(Health - Damage * DeltaTime);
	}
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