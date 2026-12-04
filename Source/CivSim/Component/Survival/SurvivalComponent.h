#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SurvivalComponent.generated.h"

class UInventoryComponent;
class UResourceDefinition;

UENUM(BlueprintType)
enum class EComfortState : uint8
{
	Comfortable,
	Cold,
	Hot
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivalChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivalDeathSignature);

/**
 * Player and villager needs: health, food, water, and temperature comfort.
 * Values are 0-100. Food and water decay. Extreme needs drain health.
 */
UCLASS(ClassGroup = (CivSim), meta = (BlueprintSpawnableComponent))
class CIVSIM_API USurvivalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivalComponent();

	UFUNCTION(BlueprintCallable, Category = "CivSim|Survival")
	void Eat(float Amount);

	UFUNCTION(BlueprintCallable, Category = "CivSim|Survival")
	void Drink(float Amount);

	/** Eat one unit from the owner's inventory. Returns false if none is available. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Survival")
	bool ConsumeFoodFromInventory();

	/** Drink one unit from the owner's inventory. Returns false if none is available. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Survival")
	bool ConsumeWaterFromInventory();

	/** World temperature in Celsius. Seasons and campfires write this. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Survival")
	void SetAmbientTemperature(float Celsius);

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetFood() const { return Food; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetWater() const { return Water; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetComfort() const { return Comfort; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetHealthNormalized() const { return Health / 100.f; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetFoodNormalized() const { return Food / 100.f; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetWaterNormalized() const { return Water / 100.f; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	float GetComfortNormalized() const { return Comfort / 100.f; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	EComfortState GetComfortState() const { return ComfortState; }

	UFUNCTION(BlueprintPure, Category = "CivSim|Survival")
	bool IsAlive() const { return Health > 0.f; }

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Survival")
	FSurvivalChangedSignature OnSurvivalChanged;

	UPROPERTY(BlueprintAssignable, Category = "CivSim|Survival")
	FSurvivalDeathSignature OnDeath;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float Health = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float Food = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float Water = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CivSim|Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float Comfort = 100.f;

	/** Food points lost per second. 100 / 0.08 is about 20 minutes. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Rates", meta = (ClampMin = "0"))
	float FoodDecayPerSecond = 0.08f;

	/** Water points lost per second. Empties faster than food. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Rates", meta = (ClampMin = "0"))
	float WaterDecayPerSecond = 0.12f;

	/** How fast comfort chases the temperature. Higher feels snappier. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Rates", meta = (ClampMin = "0"))
	float ComfortAdjustPerSecond = 2.f;

	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Damage", meta = (ClampMin = "0"))
	float StarvationDamagePerSecond = 1.f;

	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Damage", meta = (ClampMin = "0"))
	float DehydrationDamagePerSecond = 2.f;

	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Damage", meta = (ClampMin = "0"))
	float ExposureDamagePerSecond = 0.5f;

	/** Comfort at or below this counts as exposure and starts draining health. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Temperature", meta = (ClampMin = "0", ClampMax = "100"))
	float ExposureComfortThreshold = 15.f;

	/** Air temperature that leaves comfort alone. Celsius. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Temperature")
	float IdealTemperature = 20.f;

	/** Degrees away from ideal before comfort starts falling. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Temperature", meta = (ClampMin = "0"))
	float ComfortableRange = 8.f;

	/** Degrees of error that drive comfort all the way to 0. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Temperature", meta = (ClampMin = "1"))
	float SevereTemperatureDelta = 25.f;

	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Items")
	TObjectPtr<UResourceDefinition> FoodItem;

	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Items")
	TObjectPtr<UResourceDefinition> WaterItem;

	/** Food points restored by one inventory unit. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Items", meta = (ClampMin = "0"))
	float FoodPerItem = 25.f;

	/** Water points restored by one inventory unit. */
	UPROPERTY(EditAnywhere, Category = "CivSim|Survival|Items", meta = (ClampMin = "0"))
	float WaterPerItem = 30.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Survival|Temperature")
	float AmbientTemperature = 20.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CivSim|Survival|Temperature")
	EComfortState ComfortState = EComfortState::Comfortable;

private:
	float ClampNeed(float Value) const;
	void ApplyNeeds(float DeltaTime);
	void BroadcastIfChanged(float PreviousHealth, float PreviousFood, float PreviousWater, float PreviousComfort);
};