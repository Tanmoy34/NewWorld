#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Component/Inventory/InventoryItemStack.h"
#include "ProductionComponent.generated.h"

class APawn;
class UInventoryComponent;
class UProductionRecipe;

/** What a production building is doing right now. Drives VFX, UI text and tick cost. */
UENUM(BlueprintType)
enum class EProductionState : uint8
{
	Idle UMETA(DisplayName = "Idle", ToolTip = "No valid Active Recipe is assigned, so the building does nothing."),

	Paused UMETA(DisplayName = "Paused", ToolTip = "Manually paused via Set Production Paused. Current craft progress is preserved."),

	WaitingForInputs UMETA(DisplayName = "Waiting For Inputs", ToolTip = "Ready to craft, waiting until the Input Inventory holds every ingredient of the recipe."),

	Crafting UMETA(DisplayName = "Crafting", ToolTip = "Inputs were consumed and the craft timer is running toward Craft Duration."),

	OutputBlocked UMETA(DisplayName = "Output Blocked", ToolTip = "The Output Inventory cannot hold all recipe outputs. Resumes automatically the moment space is freed.")
};

/**
 * Fires whenever the building changes state.
 * @param OldState  The state the building was in before this change.
 * @param NewState  The state the building just entered.
 * Use it in Blueprint to toggle smoke VFX, animations, sound loops or status text.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FProductionStateChangedSignature,
	EProductionState, OldState,
	EProductionState, NewState);

/**
 * Fires when the selected recipe changes.
 * @param PreviousRecipe  The recipe that was active before (may be None).
 * @param NewRecipe       The recipe that is active now (may be None).
 * Use it in UI to refresh recipe icons, input slots and filter hints.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FProductionRecipeChangedSignature,
	UProductionRecipe*, PreviousRecipe,
	UProductionRecipe*, NewRecipe);

/**
 * Fires each time a finished batch of outputs is deposited into the Output Inventory.
 * @param CompletedRecipe      The recipe that just produced its outputs.
 * @param TotalCompletedCycles How many cycles this building has completed since BeginPlay.
 * Use it for completion SFX, popups or settlement statistics.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FProductionCraftCompletedSignature,
	UProductionRecipe*, CompletedRecipe,
	int32, TotalCompletedCycles);

/**
 * Fires when a player opens or closes this building's screen.
 * @param bIsOpen  True when the screen should be created, false when it should be removed.
 * @param User     The pawn that opened or closed the building.
 * Exact counterpart of Storage Component -> On Storage Open Changed.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FProductionOpenChangedSignature,
	bool, bIsOpen,
	APawn*, User);

/**
 * The brain of a production building (Sawmill, Refinery, Workshop, Weapon Factory...).
 *
 * Drop it on a building Actor next to two Inventory Components named InputInventory and
 * OutputInventory. It auto-discovers them in BeginPlay, whitelists the Input Inventory to
 * the active recipe's ingredients, locks the Output Inventory against player deposits,
 * consumes inputs, runs the craft timer and deposits outputs - never losing an item.
 *
 * Typical flow (Blueprint):
 *   Interact on the building -> Toggle For (player pawn)
 *   -> On Production Open Changed creates the building screen
 *   -> bind On Production State Changed for VFX and Get Progress Normalized for the bar.
 */
UCLASS(ClassGroup = (CivSim), meta = (BlueprintSpawnableComponent), DisplayName = "Production Component")
class CIVSIM_API UProductionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UProductionComponent();

	// --- Events -----------------------------------------------------------------

	/** Fires on every state change. Use it for smoke VFX, sounds and status text. */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Production|Events")
	FProductionStateChangedSignature OnProductionStateChanged;

	/** Fires when Active Recipe changes. Use it to refresh recipe UI. */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Production|Events")
	FProductionRecipeChangedSignature OnActiveRecipeChanged;

	/** Fires each time outputs are deposited into the Output Inventory. */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Production|Events")
	FProductionCraftCompletedSignature OnCraftCompleted;

	/** Fires true when a player opens this building's screen, false when it closes. */
	UPROPERTY(BlueprintAssignable, Category = "CivSim|Production|Events")
	FProductionOpenChangedSignature OnProductionOpenChanged;

	// --- Configuration ----------------------------------------------------------

	/** Every recipe this building knows how to craft. One for a Sawmill, several for a Workshop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production")
	TArray<TObjectPtr<UProductionRecipe>> AvailableRecipes;

	/** Currently selected recipe. When None at BeginPlay the first entry of Available Recipes is picked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production")
	TObjectPtr<UProductionRecipe> ActiveRecipe = nullptr;

	/** Crafting speed multiplier. 1.0 = the recipe's own duration, 2.0 = twice as fast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production", meta = (ClampMin = "0.01"))
	float ProductionSpeedMultiplier = 1.0f;

	/** When true the building starts paused and waits for Set Production Paused (false). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production")
	bool bStartPaused = false;

	/** Automatically whitelists the Input Inventory to the ingredients of the recipe(s) below. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production|Inventories")
	bool bAutoFilterInputInventory = true;

	/** Whitelist ingredients of every entry in Available Recipes instead of just the active one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production|Inventories", meta = (EditCondition = "bAutoFilterInputInventory"))
	bool bAllowInputsFromAllAvailableRecipes = false;

	/** Sets Output Inventory -> Allow Transfer In to false so players can only withdraw from it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production|Inventories")
	bool bLockOutputTransfersIn = true;

	/** Component name (or component tag "Input") used to auto-discover the Input Inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production|Inventories")
	FName InputInventoryComponentName = TEXT("InputInventory");

	/** Component name (or component tag "Output") used to auto-discover the Output Inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production|Inventories")
	FName OutputInventoryComponentName = TEXT("OutputInventory");

	/** Prints colour-coded on-screen and Output Log messages for every production step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CivSim|Production|Debug")
	bool bDebugScreenMessages = false;

	// --- Setup & inventory access ------------------------------------------------

	/**
	 * Optional manual binding when the building uses custom component names.
	 * Unbinds the previous inventories, applies the filter and transfer lock, binds the
	 * contents-changed delegates and re-evaluates production.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production|Inventories")
	void SetupInventories(UInventoryComponent* InInputInventory, UInventoryComponent* InOutputInventory);

	/** The inventory players deposit raw ingredients into. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production|Inventories")
	UInventoryComponent* GetInputInventory() const;

	/** The inventory finished products land in, and that players withdraw from. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production|Inventories")
	UInventoryComponent* GetOutputInventory() const;

	// --- Recipe & production control ---------------------------------------------

	/**
	 * Selects a new recipe. Any valid recipe is accepted, even one outside Available
	 * Recipes (a warning is logged in that case so designer mistakes are visible).
	 * When a craft is in progress and bRefundInProgressInputs is true, the consumed
	 * ingredients are returned to the Input Inventory, bypassing its filter so nothing
	 * is ever lost. Pass None to stop production entirely.
	 * @return True when the recipe was applied.
	 */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production")
	bool SetActiveRecipe(UProductionRecipe* NewRecipe, bool bRefundInProgressInputs = true);

	/** Convenience node for UI combo boxes and buttons that index Available Recipes. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production")
	bool SetActiveRecipeByIndex(int32 RecipeIndex, bool bRefundInProgressInputs = true);

	/** Pauses or resumes crafting without losing the current Elapsed Craft Time. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production")
	void SetProductionPaused(bool bPaused);

	/** Pauses when running, resumes when paused. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production")
	void ToggleProductionPaused();

	/** Cancels the current craft cycle, optionally returning the consumed ingredients. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production")
	void CancelCurrentCraft(bool bRefundInputs = true);

	// --- Pure state & UI queries --------------------------------------------------

	/** What the building is doing right now. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	EProductionState GetProductionState() const { return ProductionState; }

	/** The recipe currently selected, or None. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	UProductionRecipe* GetActiveRecipe() const { return ActiveRecipe; }

	/** Every recipe this building can craft, ready to feed a UI list. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	TArray<UProductionRecipe*> GetAvailableRecipes() const;

	/** True only while the craft timer is actually running. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	bool IsCrafting() const { return ProductionState == EProductionState::Crafting; }

	/** True while production is manually paused. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	bool IsProductionPaused() const { return bProductionPaused; }

	/** Recipe-time seconds elapsed in the current cycle. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	float GetElapsedCraftTime() const { return ElapsedCraftTime; }

	/** Craft Duration of the active recipe, or 0 when there is none. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	float GetCurrentCraftDuration() const;

	/** Real-world seconds left in this cycle, already divided by Production Speed Multiplier. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	float GetRemainingCraftTime() const;

	/** 0.0 to 1.0, ready to bind straight to a UMG Progress Bar. Stays at 1.0 while Output Blocked with finished goods waiting. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	float GetProgressNormalized() const;

	/** How many craft cycles this building instance has completed. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	int32 GetCompletedCyclesCount() const { return CompletedCycles; }

	/** True when the Input Inventory holds every ingredient of the active recipe. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	bool HasRequiredInputs() const;

	/** True when the Output Inventory can hold all pending or recipe outputs at once. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	bool CanOutputFit() const;

	/** Human-readable status for UI and debugging: "No Recipe", "Paused", "Waiting for Inputs", "Crafting...", "Output Full". */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production")
	FText GetStatusText() const;

	// --- Player UI open / close ---------------------------------------------------

	/** Opens this building for a pawn and holds that pawn still until Close. One user at a time. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production|UI")
	bool OpenFor(APawn* User);

	/** Closes the building screen and releases the pawn's movement lock. Called automatically in EndPlay. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production|UI")
	void Close();

	/** Closes when already open for this pawn, otherwise opens for it. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production|UI")
	bool ToggleFor(APawn* User);

	/** True while a pawn has this building's screen open. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production|UI")
	bool IsProductionOpen() const { return CurrentUser.IsValid(); }

	/** The pawn that has this building open, or None. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production|UI")
	APawn* GetCurrentUser() const { return CurrentUser.Get(); }

	/** The inventory of the pawn that has this open. Pass it as Target on transfer nodes. */
	UFUNCTION(BlueprintPure, Category = "CivSim|Production|UI")
	UInventoryComponent* GetUserInventory() const;

	// --- Debug --------------------------------------------------------------------

	/** Prints owner, state, recipe, progress and both inventories to screen and LogCivSim. */
	UFUNCTION(BlueprintCallable, Category = "CivSim|Production|Debug")
	void DebugPrintProductionStatus() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Single hook that turns a real frame delta into production time.
	 * Today it only applies Production Speed Multiplier. A future UWorldClockSubsystem
	 * (game time, pause, 2x, 4x) plugs in here alone, so no Blueprint and no state
	 * logic ever has to change.
	 */
	virtual float GetProductionDeltaTime(float RawDeltaTime) const;

	/** Live state of the building. Visible in the Details panel while playing. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "CivSim|Production|Runtime")
	EProductionState ProductionState = EProductionState::Idle;

	/** Finished goods waiting for room in the Output Inventory. Never discarded. */
	UPROPERTY(VisibleInstanceOnly, Category = "CivSim|Production|Runtime")
	TArray<FInventoryItemStack> PendingOutputs;

	/** Ingredients already taken out of the Input Inventory for the running cycle, used for refunds. */
	UPROPERTY(VisibleInstanceOnly, Category = "CivSim|Production|Runtime")
	TArray<FInventoryItemStack> ConsumedInputsForCurrentCycle;

private:
	/** Finds the two inventories by name, then component tag, then a case-insensitive name match. */
	void AutoDiscoverInventories();

	/** Binds / unbinds On Inventory Contents Changed so the building wakes up on item changes. */
	void BindInventoryDelegates();
	void UnbindInventoryDelegates();

	UFUNCTION()
	void HandleInventoryContentsChanged();

	/** Applies the resource whitelist and the output transfer lock from the current settings. */
	void ApplyInventorySettings();

	/** Central state machine: deposits pending outputs, starts cycles and picks the new state. */
	void EvaluateProduction();

	/** Moves the active recipe's ingredients out of the Input Inventory into ConsumedInputsForCurrentCycle. */
	bool ConsumeInputs();

	/** Returns ConsumedInputsForCurrentCycle to the Input Inventory, bypassing the filter so nothing is lost. */
	void RefundConsumedInputs();

	/** Tries to deposit PendingOutputs. Returns true when everything landed. */
	bool TryDepositPendingOutputs();

	void SetProductionState(EProductionState NewState);
	void UpdateTickEnabled();
	void DebugMessage(const FString& Message, const FColor& Color) const;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> InputInventory = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> OutputInventory = nullptr;

	/** Recipe-time seconds elapsed in the current cycle. */
	float ElapsedCraftTime = 0.f;

	int32 CompletedCycles = 0;
	bool bProductionPaused = false;

	/** Guards against re-entry while our own AddItem / RemoveItem calls fire contents-changed. */
	bool bEvaluating = false;

	TWeakObjectPtr<APawn> CurrentUser;
};
