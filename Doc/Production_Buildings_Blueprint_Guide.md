# Production Buildings — Blueprint Implementation Guide

Everything below is built in the Editor. The C++ side (`UProductionRecipe`, `UProductionComponent`,
and the new filter / transfer-lock / multi-stack checks on `UInventoryComponent`) is already compiled
and needs no further code.

---

## 1. Create the recipe assets

For each recipe:

1. Content Browser → **Add → Miscellaneous → Data Asset** → pick **Production Recipe** → name it
   `PR_SawPlanks`, `PR_SmeltIron`, etc.
2. Open it and fill in:

| Field | What to put in it |
|---|---|
| Recipe Id | Optional. Leave `None` and the asset name is used as the save key. |
| Display Name | What the player reads, e.g. `Saw Planks`. |
| Description | Optional flavour / tooltip text. |
| Icon | Texture for recipe buttons. |
| Inputs | One row per ingredient: the `DA_ResourceDefinition` plus the quantity consumed per cycle. |
| Outputs | One row per product: the `DA_ResourceDefinition` plus the quantity produced per cycle. |
| Craft Duration | Seconds for one cycle at 1x speed. |

Examples: `1x R_Wood → 2x R_Plank` in `3.0s`; `2x R_IronOre + 1x R_Coal → 1x R_IronIngot` in `5.0s`;
`1x R_IronIngot → 2x R_Plate + 4x R_Screw`.

The asset validator warns you in the Editor if a recipe has no usable input or output rows, so run
**Asset Actions → Validate Assets** on the recipe folder after a batch edit.

---

## 2. Build `BP_ProductionBuilding_Base`

1. **Add → Blueprint Class → Actor**, name it `BP_ProductionBuilding_Base`. This is the parent for
   Sawmill, Refinery, Workshop and Weapon Factory.
2. In the Components panel add:
   - **Static Mesh** (the building) — make it the root or child of `DefaultSceneRoot`.
   - **Inventory Component** → rename it exactly **`InputInventory`**.
   - **Inventory Component** → rename it exactly **`OutputInventory`**.
   - **Production Component**.
   - Whatever interaction component/collision your `InteractionComponent` setup expects.

   The names matter: `ProductionComponent` finds them by name in `BeginPlay`. If you prefer other
   names, either set **Input/Output Inventory Component Name** on the Production Component, add the
   component tags `Input` / `Output`, or call **Setup Inventories** manually on `BeginPlay`.

3. Select **InputInventory** and set **Max Slots** (e.g. `6`) and **Max Stack Size** if you use one.
   Leave the filter fields alone — the Production Component fills them automatically.
4. Select **OutputInventory** and set **Max Slots** (e.g. `6`). Leave **Allow Transfer In** checked;
   the Production Component unchecks it at runtime so players can only withdraw.
5. Select **Production Component** and set:
   - **Available Recipes** → add your `PR_*` assets. A Sawmill gets one, a Workshop several.
   - **Active Recipe** → leave empty to auto-select the first entry.
   - **Production Speed Multiplier** → `1.0`.
   - **Debug Screen Messages** → check this while testing; uncheck for shipping.

---

## 3. Wire interaction (open / close the screen)

In `BP_ProductionBuilding_Base`'s Event Graph, from whatever your interaction system calls
(the same place `StorageComponent → Toggle For` is called today):

```
[Interact (Player Pawn)] → Production Component → Toggle For (User = Player Pawn)
```

Then bind the open event, exactly like the storage chest:

```
Event BeginPlay
  → Bind Event to On Production Open Changed (Production Component)

Custom Event: OnProductionOpenChanged (bIsOpen, User)
  Branch (bIsOpen)
    True  → Create Widget (WBP_ProductionScreen) → Set Owning Building = self → Add to Viewport
            → Set Input Mode Game And UI + Show Mouse Cursor
    False → Remove from Parent → Set Input Mode Game Only + Hide Mouse Cursor
```

Movement is locked and released for you by `OpenFor` / `Close` — don't lock it again yourself.
A close button in the widget should call **Production Component → Close**, not just Remove from Parent.

---

## 4. Build `WBP_ProductionScreen`

Give the widget one variable: `OwningBuilding` (type `Production Component`, Instance Editable +
Expose on Spawn). From it you can reach everything.

**Layout:** left = input slots, middle = recipe + progress, right = output slots, plus the player's
inventory panel.

| Widget | Binding / action |
|---|---|
| Progress bar | Bind Percent → `OwningBuilding → Get Progress Normalized` |
| Status text | Bind Text → `OwningBuilding → Get Status Text` |
| Time remaining | `Get Remaining Craft Time` |
| Recipe name / icon | `Get Active Recipe` → `Display Name` / `Icon` |
| Recipe combo box | Fill from `Get Available Recipes`; on selection call `Set Active Recipe By Index` |
| Pause button | `Toggle Production Paused` |
| Input slot list | `Get Input Inventory → Get Items`, then `Get Typed Stack Resource` (Resource Class = `DA_ResourceDefinition`) per row |
| Output slot list | `Get Output Inventory → Get Items`, same helper |

Reading recipe rows in UI uses the static helper **Production Recipe → Get Typed Stack Resource**
(same idea as the inventory one) so you never need a Cast node.

Refresh the slot lists by binding **On Inventory Contents Changed** on both building inventories and
on the player's inventory; rebuild the list from scratch each time.

**Moving items:**

- Player → building input: `PlayerInventory → Transfer Stack To (Target = Input Inventory, Stack Index)`.
  Items the recipe doesn't use are silently refused and stay with the player — that's the whitelist working.
- Building output → player: `OutputInventory → Transfer Stack To (Target = Player Inventory, Stack Index)`.
- The reverse (player → output) returns `0` on purpose.

Bind **On Production State Changed** and **On Craft Completed** for VFX, loop sounds and popups.

---

## 5. Make the child buildings

Create `BP_Sawmill`, `BP_Refinery`, `BP_Workshop`, `BP_WeaponFactory` as children of
`BP_ProductionBuilding_Base`. In each child only change:

- the Static Mesh and any VFX/sound components,
- **Available Recipes** on the Production Component,
- inventory sizes if that building needs more slots.

For a multi-recipe building that should accept ingredients for *any* of its recipes at once, check
**Allow Inputs From All Available Recipes** on the Production Component.

---

## 6. Test checklist (5 minutes, no UI needed)

With **Debug Screen Messages** checked on the Production Component:

1. Place `BP_Sawmill` in the level, Play.
   - Green message: inventories bound. A red message means the components are misnamed.
2. Walk up, interact, and transfer `R_Wood` into the building, or temporarily call
   `Input Inventory → Add Item (R_Wood, 10)` from a debug key.
   - Cyan "Crafting" message appears, then a green "Craft complete" per cycle.
3. Drop a `R_Fruit` on it — it should stay in the player's inventory (filter working).
4. Set **Output Inventory → Max Slots** to `1` and let it fill.
   - State goes to **Output Full**, progress bar stays at 100%, and nothing is lost.
   - Take the planks out: the pending batch deposits instantly and the next cycle starts.
5. Press a debug key bound to **Debug Print Production Status** to dump state, recipe, progress and
   both inventories to the screen and the Output Log (`LogCivSim`).

---

## Notes for later

- `Production Speed Multiplier` is the only knob affecting craft rate today. When the world clock
  (game time / pause / 2x / 4x) lands, it plugs into the single protected
  `GetProductionDeltaTime` method in C++ — no Blueprint rework.
- The component only ticks while actually crafting, so a hundred idle buildings cost nothing.
