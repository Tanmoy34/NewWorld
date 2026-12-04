# The New World — Design Document & Production Roadmap

> Project codename: **CivSim** · Unreal Engine 5.8 · Single-player · Windows
> Status: pre-production
> This is the single master document for the project. Sections 1–9 define the game,
> section 10 is the build order, section 11 is the full art and UI requirement list.

---

## Table of contents

1. [Pitch](#1-pitch)
2. [The core idea](#2-the-core-idea)
3. [Design pillars](#3-design-pillars)
4. [The player](#4-the-player)
5. [Simulation systems](#5-simulation-systems)
6. [Map mode](#6-map-mode)
7. [Art direction](#7-art-direction)
8. [Scope boundaries](#8-scope-boundaries)
9. [Vertical slice definition](#9-vertical-slice-definition)
10. [Production roadmap](#10-production-roadmap)
11. [Requirements — 3D meshes and UI](#11-requirements)
12. [Current state of the codebase](#12-current-state-of-the-codebase)

---

## 1. Pitch

You are one person dropped into an empty world. You survive, you gather others, and the
settlement they build around you grows into a civilization that eventually no longer needs
you — played from the ground in third person, and from above as a living strategic map.

## 2. The core idea

Most civilization games are spreadsheets seen from orbit. Most survival games never grow past a
hut. **The New World** sits between the two: you never leave your character, but the scale of
what your character influences keeps increasing — from "chop a tree" to "order a road built
between two districts."

The camera is the expression of that idea. The same world is viewed two ways:

| Mode | Camera | What you do |
| --- | --- | --- |
| **Ground** | Third person, perspective | Act personally: gather, build, talk, fight |
| **Map** | Top-down, orthographic | Act as a leader: zone, assign, plan, read the sim |

Switching is instant and does not pause the world. This already exists in code as
`UMapCameraLibrary::ToggleMapCamera`.

## 3. Design pillars

1. **One continuous world.** No separate strategy layer, no loading between scales. What you see
   on the map is the actual simulated world.
2. **People, not resource counters.** Every villager is an agent with needs, a job, a home and an
   opinion. Population 40 means forty pathfinding, deciding actors.
3. **The player becomes optional.** Early game you do everything by hand. Late game the
   settlement runs without you. Progress is measured by how much you can stop doing.
4. **Readable simulation.** If a villager is unhappy you can find out exactly why, in one click.
   No hidden modifiers.

## 4. The player

Third-person character on a navmesh world. Verbs:

- **Move / interact** — Enhanced Input, context-sensitive interact on a traced actor
- **Gather** — timed interaction against a resource node, yields into personal inventory
- **Build** — place a building ghost from a catalogue, creating a construction site
- **Command** — in Map mode, issue settlement-level orders
- **Survive** — hunger and stamina, light enough to pressure without becoming the game

## 5. Simulation systems

### 5.1 Villagers (the heart of the game)

Each villager is an AI pawn driven by **StateTree** (plugin already enabled).

- **Needs**: hunger, rest, warmth, safety, social. Decay on tick, drive utility scoring.
- **Jobs**: forester, farmer, miner, builder, hauler, guard. A job is a StateTree asset plus a
  workplace binding.
- **Daily loop**: wake → workplace → job tasks → eat → socialise → sleep.
- **Mood**: derived from unmet needs, housing quality and recent events. Low mood reduces output
  and eventually makes villagers leave.

Decision layer is **utility-scored, StateTree-executed**: a lightweight scorer picks the
activity, StateTree runs it. This keeps "why did he do that" debuggable.

### 5.2 Economy

- **Resources**: wood, stone, food, fibre, ore, tools, gold.
- **Storage is physical.** Resources live in stockpile actors in the world, not a global int.
  Hauling between producer and stockpile is real work by real villagers. This is what makes
  settlement layout matter.
- **Production chains**: tree → log → plank; ore → ingot → tool; grain → flour → bread.
- **Buildings** are workplaces with input slots, output slots, assigned workers and a recipe.

### 5.3 Construction

Placement (ghost, validity, rotation, snapping) → construction site actor → builders haul
materials → progress accrues per builder-second → finished building registers with the settlement.

### 5.4 Settlement & growth

- Settlement subsystem owns population, stockpile totals, happiness and tech.
- **Immigration**: newcomers arrive given surplus food, spare housing and decent mood.
- **Tiers**: Camp → Hamlet → Village → Town → City. Each tier unlocks buildings and adds demands.

### 5.5 Time

Day/night cycle with a scalable clock (pause, 1×, 2×, 4×). Seasons on top: winter cuts farm
output and raises warmth needs, which is the pressure that forces planning ahead.

### 5.6 Threats

Deliberately late. Wildlife first, then raiders on a timer tied to settlement wealth. Guards are
another job with a different StateTree. Combat reuses the villager agent stack.

## 6. Map mode

Not a minimap. A real top-down orthographic view of the live world with a data overlay layer:
territory and zone painting, per-villager activity icons, heatmaps (happiness, resource density,
haul distance), and order issuing (designate to clear, queue buildings, reassign jobs).

## 7. Art direction

Stylised low-poly realism, readable at both camera distances. Silhouettes matter more than
texture detail because half the game is viewed from 40 metres up. Palette shifts with season.
Target budget: villagers ≤ 8k tris, buildings ≤ 10k tris, props ≤ 1k tris, one shared trim-sheet
material per category to keep draw calls low with large populations.

## 8. Scope boundaries

- **No multiplayer in v1.** Design structurally for it (authoritative subsystems, no UI-held
  state) but do not build it.
- **No procedural world generation in v1.** Hand-authored map.
- **No deep combat system.**
- **No modding API in v1.**

## 9. Vertical slice definition

The slice is done when, in one unbroken session:

1. The player walks a hand-made map in third person.
2. Chops a tree, carries wood to a stockpile.
3. Places a house; a villager hauls materials and builds it.
4. A second villager immigrates because there is food and a bed.
5. Both work jobs, eat and sleep through a day/night cycle.
6. The player toggles to map mode, sees both villagers and their activity, and reassigns a job.

If that loop is fun for ten minutes, the game is real.

---

## 10. Production roadmap

**The rule behind the ordering:** never build a system before the thing it reads from exists.
Villagers need a world to walk and resources to carry. Jobs need buildings. Immigration needs
food and housing. Follow the order and you never write a stub you have to delete later.

**Legend** — `C++` core/simulation, `BP` composition and tuning, `Data` DataAsset/DataTable.
Effort is in working days for one developer; relative weight, not a promise.

### Phase 0 — Foundations

Nothing here is visible to a player. All of it is load-bearing.

| # | Task | Where | Days |
| --- | --- | --- | --- |
| 0.1 | Folder and naming convention for `Source/CivSim` — `Core/`, `World/`, `AI/`, `Economy/`, `Build/`, `UI/`. Move `UI/Map` into it. | C++ | 0.5 |
| 0.2 | `UCivSimGameInstance` + `ACivSimGameMode`, `ACivSimPlayerController`, `ACivSimCharacter` skeletons | C++ | 1 |
| 0.3 | Logging categories per system, on-screen debug overlay behind a console command | C++ | 0.5 |
| 0.4 | `UCivSimSettings` developer settings — tuning numbers live here or in DataAssets, never hardcoded | C++ | 0.5 |
| 0.5 | Pick ONE map as the dev map, archive the others (you currently have three) | — | 0.25 |

**Done when:** you launch into your dev map with your own GameMode and see a debug overlay.

### Phase 1 — The player on the ground

| # | Task | Where | Days |
| --- | --- | --- | --- |
| 1.1 | Enhanced Input: `IMC_Default`, move/look/jump/interact/toggle-map actions | Data + C++ | 1 |
| 1.2 | Third-person character with spring arm camera | C++ + BP | 1 |
| 1.3 | **Interaction system**: `UInteractableComponent` + trace-based `UInteractorComponent` with prompt. Everything later hangs off this. | C++ | 2 |
| 1.4 | Camera controller owning ground ↔ map transitions, wrapping `UMapCameraLibrary`, with blend and per-mode input mapping | C++ | 2 |
| 1.5 | Navmesh on the dev map, verified with a test AI | — | 0.5 |

**Done when:** you walk, look at a cube, get a prompt, press E, and flip to top-down ortho and
back without the controls fighting you.

### Phase 2 — Resources and inventory

First system with real data design. Get the model right here and everything downstream is easy.

| # | Task | Where | Days |
| --- | --- | --- | --- |
| 2.1 | `UResourceDefinition` DataAsset (id, name, icon, mesh, stack size, weight) | C++ + Data | 1 |
| 2.2 | `FItemStack` struct and `UInventoryComponent` (add/remove/query/capacity, change delegates) | C++ | 2 |
| 2.3 | `AResourceNode` — interactable, yields over time, depletes, optionally regrows | C++ + BP | 1.5 |
| 2.4 | `AStockpile` — an inventory in the world with mesh swaps as it fills | C++ + BP | 1.5 |
| 2.5 | Minimal UMG: resource bar + player inventory panel | BP | 1 |

**Done when:** you chop a tree by hand, inventory fills, you deposit to a stockpile, HUD moves.

### Phase 3 — The first villager

The riskiest phase. Budget more than you think; this is where the game lives or dies.

| # | Task | Where | Days |
| --- | --- | --- | --- |
| 3.1 | `AVillager` pawn + `AVillagerAIController` with navmesh move | C++ | 1 |
| 3.2 | `UNeedsComponent` — hunger, rest, warmth, social; decay, thresholds, delegates | C++ | 1.5 |
| 3.3 | **Task system**: `FVillagerTask` (goto, gather, haul, build, consume) and a per-villager queue. StateTree executes tasks; it does not decide them. | C++ | 3 |
| 3.4 | Utility scorer picking the next task from needs + job + available work | C++ | 2.5 |
| 3.5 | StateTree asset wiring task types to real actions | Data + BP | 2 |
| 3.6 | Villager debug view: floating text with current task and the score that chose it | C++ | 1 |

**Done when:** one villager, uninstructed, chops wood, hauls it to a stockpile, and eats when
hungry — and you can see on screen why he chose each thing.

> Do not skip 3.6. Every bug for the rest of the project is "why is he doing that."

### Phase 4 — Buildings and construction

| # | Task | Where | Days |
| --- | --- | --- | --- |
| 4.1 | `UBuildingDefinition` DataAsset (mesh, footprint, cost, build time, worker slots, recipe) | C++ + Data | 1 |
| 4.2 | Placement mode: ghost mesh, grid snap, rotate, red/green validity vs terrain and overlaps | C++ | 2.5 |
| 4.3 | `AConstructionSite` — required materials, accepts deliveries, accrues progress, spawns the building | C++ | 2 |
| 4.4 | Haul-to-site and build tasks added to the villager task system | C++ | 1.5 |
| 4.5 | `ABuilding` base + workplace component (worker slots, input/output inventories, recipe tick) | C++ | 2 |
| 4.6 | First three buildings: **House**, **Woodcutter's Hut**, **Farm** | Data + BP | 2 |
| 4.7 | Build catalogue UI | BP | 1.5 |

**Done when:** you place a house, a villager builds it, and a second villager assigned to the
woodcutter's hut produces logs on his own.

### Phase 5 — Settlement layer

| # | Task | Where | Days |
| --- | --- | --- | --- |
| 5.1 | `UWorldClockSubsystem` — day/night, speed controls, season counter, events | C++ | 1.5 |
| 5.2 | `USettlementSubsystem` — population registry, aggregate stockpile query, happiness, tier | C++ | 2 |
| 5.3 | Job assignment: villager ↔ workplace binding, with a jobs panel | C++ + BP | 2 |
| 5.4 | Housing: beds as a need, villagers claim a home, homeless lose mood | C++ | 1.5 |
| 5.5 | Immigration: newcomers spawn at a map edge past food/housing/mood thresholds | C++ | 1 |
| 5.6 | Settlement tiers, unlock gating on the build catalogue | C++ + Data | 1.5 |
| 5.7 | Save/load via `USaveGame` — do it NOW, while there are few systems to serialise | C++ | 3 |

**Done when:** the vertical slice in §9 plays end to end.

> **This is the milestone that matters. Stop here and play it for an hour before continuing.**

### Phase 6 — Map mode becomes a real interface

Only worth building once there is a simulation worth looking at.

| # | Task | Where | Days |
| --- | --- | --- | --- |
| 6.1 | Map-mode input: pan, edge-scroll, zoom via ortho width, click-select | C++ | 2 |
| 6.2 | Villager icons and activity indicators rendered in map mode | C++ + BP | 2 |
| 6.3 | Selection and inspector panel — click a villager or building, see everything | BP | 2 |
| 6.4 | Zone painting: farmland, forestry, housing; villagers respect zones | C++ | 3 |
| 6.5 | Overlays: happiness, resource density, haul-distance heatmap | C++ + BP | 2.5 |
| 6.6 | Area orders: designate-to-clear, queued construction | C++ | 2 |

### Phase 7 — Depth

Now, and only now, add the things that make it a long game.

| # | Task | Days |
| --- | --- | --- |
| 7.1 | Production chains: plank, flour/bread, ingot/tools | 3 |
| 7.2 | Seasons affecting yields and warmth; winter as core pressure | 2 |
| 7.3 | Tech/progression tree gating buildings and recipes | 3 |
| 7.4 | Villager identity: names, traits, relationships, families | 3 |
| 7.5 | Wildlife, then raiders; guard job and simple combat on the villager stack | 5 |
| 7.6 | Events — illness, bumper harvest, wandering trader | 3 |

### Phase 8 — Production polish

Audio pass · VFX pass · full UI art pass · main menu and settings · tutorial or guided opening ·
performance pass (villager tick budgeting, significance manager, instanced meshes) · balance.

### If you only remember three things

1. **Phase 3 is the project.** Villager AI is the hardest and most important work. Everything
   before it feeds it; everything after decorates it.
2. **Build save/load at Phase 5.7, not at the end.** Retrofitting serialisation across twenty
   systems is how projects die.
3. **Do not touch Phase 7 before the Phase 5 slice is fun.** Content on top of a loop that isn't
   fun yet just makes the problem more expensive to fix.

### Suggested immediate next step

Phase 0.5 (collapse to one dev map) then Phase 1.3 (the interaction system). Those two unblock
the widest set of later work for the least effort.

---

## 11. Requirements

Everything in this section is scoped to **the current plan, Phases 0–6 (through the vertical
slice and map mode)**. Phase 7 content is listed separately at the end as deferred. Priority
column: **P0** = needed for the vertical slice, **P1** = needed for map mode / Phase 6,
**P2** = deferred.

### 11.1 3D mesh requirements

#### Characters & skeletal meshes

| Asset | Type | Notes | Priority |
| --- | --- | --- | --- |
| Player character | Skeletal, ~8k tris | Humanoid, UE5 Manny skeleton so Epic animation packs work | P0 |
| Villager base — male | Skeletal, ~6k tris | Same skeleton as player, shares animation blueprint | P0 |
| Villager base — female | Skeletal, ~6k tris | Same skeleton | P1 |
| Villager clothing variants ×4 | Skeletal mesh swaps or material variants | Peasant, worker, builder, guard — material tinting is enough for v1 | P1 |
| Carry attachment props | Static, socket-attached | Log on shoulder, basket, stone, plank bundle, toolbox | P0 |

One skeleton for everyone is non-negotiable at this scope — it means one animation set.

#### Animations (listed here because they gate the meshes)

| Set | Clips | Priority |
| --- | --- | --- |
| Locomotion | idle, walk, jog, run, turn in place, jump | P0 |
| Work | chop, mine, hammer/build, dig/farm, pick up, put down, carry-walk | P0 |
| Life | eat, sleep, sit, idle-chat, cold-shiver | P1 |
| Combat (deferred) | attack, hit react, death | P2 |

#### Resource nodes

| Asset | Type | Notes | Priority |
| --- | --- | --- | --- |
| Tree — pine | Static, 3 LOD + stump | Needs full, half-chopped and stump states | P0 |
| Tree — oak/broadleaf | Static, 3 LOD + stump | Second species for visual variety | P1 |
| Bush / berry plant | Static, 2 states | Full and harvested | P1 |
| Rock — small, medium, large | Static ×3 | Depletion states via scale/swap | P0 |
| Ore outcrop — iron | Static | Visually distinct from plain rock | P1 |
| Fibre plant / reeds | Static | | P1 |
| Wild grain patch | Static | | P1 |

#### Buildings

Each building needs **three mesh states**: construction scaffold, finished, and an optional
damaged/abandoned state (P2). Footprints must align to the placement grid.

| Building | Phase | Priority |
| --- | --- | --- |
| House (small, 2 beds) | 4.6 | P0 |
| Woodcutter's hut | 4.6 | P0 |
| Farm — field plot + small barn | 4.6 | P0 |
| Stockpile / storage yard (4 fill states) | 2.4 | P0 |
| Well | 5 | P1 |
| Quarry / mine entrance | 5 | P1 |
| Workshop (carpenter) | 6 | P1 |
| Bakery | 7 | P2 |
| Smithy | 7 | P2 |
| Market stall | 7 | P2 |
| Shrine | 7 | P2 |
| Guard post / palisade kit | 7 | P2 |
| Generic construction scaffold kit | 4.3 | P0 |

#### Environment & world

| Asset | Notes | Priority |
| --- | --- | --- |
| Landscape material — grass, dirt, rock, sand, snow | Layer-blended, season-tintable | P0 |
| Ground clutter | Grass cards, small rocks, flowers, fallen branches | P0 |
| Cliff / rock formation kit | 4–6 modular pieces | P1 |
| Water plane material | River and lake | P1 |
| Path / road meshes or decals | Needed once zones exist | P1 |
| Fence and wall modular kit | | P1 |
| Sky, clouds, directional light setup | Driven by the world clock | P0 |

#### Props & small items

| Asset | Notes | Priority |
| --- | --- | --- |
| Dropped-resource meshes | Log, plank, stone, ore, grain sack, bread, tool — also used as inventory icons' render source | P0 |
| Campfire | First "settlement centre" marker | P0 |
| Bed | Placed inside houses, claimable | P0 |
| Crates, barrels, sacks | Stockpile fill visuals | P0 |
| Tools held in hand | Axe, pickaxe, hammer, hoe | P0 |
| Placement grid / zone decal material | Map mode zone painting | P1 |

#### Rough mesh count for the vertical slice

Roughly **45–55 unique static meshes**, **2 skeletal meshes**, and **one landscape material
setup**. That is achievable with Quixel/Fab packs plus a small amount of custom work; only the
buildings genuinely need to be authored for consistency.

### 11.2 UI requirements

All UMG. Build a shared style set first — one `UCommonStyle`-equivalent set of button, panel,
progress-bar and text styles — so later screens cost hours, not days.

#### HUD — always on screen (Phase 2 onward)

| Widget | Contents | Priority |
| --- | --- | --- |
| Resource bar | Wood / stone / food / fibre / ore counts with icons and change-flash | P0 |
| Clock & season widget | Time of day, day number, season, speed controls (pause / 1× / 2× / 4×) | P0 |
| Population readout | Current / capacity, happiness icon | P0 |
| Interaction prompt | Context-sensitive "E — Chop tree", with a hold-progress radial | P0 |
| Notification toasts | "House completed", "A villager arrived", "Food is low" | P1 |
| Mode indicator | Shows whether you are in ground or map mode | P1 |

#### Player panels

| Widget | Contents | Priority |
| --- | --- | --- |
| Player inventory | Grid of item stacks, capacity, drag to deposit | P0 |
| Build catalogue | Category tabs, building cards with cost and requirements, locked state with unlock reason | P0 |
| Placement HUD | Cost preview, validity reason text, rotate/cancel hints | P0 |

#### Simulation panels (Phase 5–6)

| Widget | Contents | Priority |
| --- | --- | --- |
| **Villager inspector** | Name, portrait, job, needs bars, mood with a breakdown list, current task **and the reason for it**, inventory, home | P0 |
| Building inspector | Type, assigned workers with add/remove, input/output inventory, production rate, efficiency | P0 |
| Settlement overview | Population list, food surplus/deficit, production rates per resource, tier progress with requirements checklist | P1 |
| Jobs panel | Job rows with assigned/needed counts, +/- reassignment | P0 |
| Stockpile panel | Contents, capacity, filter rules | P1 |

The villager inspector is the most important screen in the game. Pillar 4 ("readable
simulation") lives or dies in that one widget — the mood breakdown must show every contributing
factor as its own line with a number.

#### Map mode UI (Phase 6)

| Widget | Contents | Priority |
| --- | --- | --- |
| Map overlay toolbar | Overlay toggles: happiness, resources, haul distance, territory | P1 |
| Zone painting toolbar | Zone type picker, brush size, erase | P1 |
| World-space villager icons | Per-villager icon showing job and current activity, scaled with zoom | P1 |
| Selection marker and info card | Lightweight hover card; full detail goes to the inspector | P1 |
| Order queue panel | Pending construction and designations | P1 |

#### Front end & system UI (Phase 8, but stub early)

| Widget | Priority |
| --- | --- |
| Main menu — new game, continue, load, settings, quit | P1 |
| Save/load browser with slot thumbnails and timestamps | P1 (pairs with 5.7) |
| Settings — graphics, audio, controls, gameplay speed defaults | P1 |
| Pause menu | P1 |
| Tutorial / objective tracker | P2 |
| Loading screen | P1 |

#### UI icon set

| Icon group | Count | Priority |
| --- | --- | --- |
| Resource icons | ~10 | P0 |
| Need icons (hunger, rest, warmth, social, safety) | 5 | P0 |
| Job icons | ~8 | P0 |
| Building category icons | ~6 | P0 |
| Mood / status icons | ~10 | P1 |
| Map overlay and zone icons | ~8 | P1 |
| Generic UI glyphs (close, lock, plus, minus, arrows, warning) | ~15 | P0 |

Roughly **60 icons total**, which is one coherent flat-vector set — commission or buy it as a
single pack rather than accumulating mismatched ones.

### 11.3 Deferred (Phase 7+)

Meshes: wildlife (deer, wolf, boar), raider characters and weapons, palisade and gate kit,
trader cart and pack animal, market and religious buildings, seasonal mesh variants (snow caps),
decorative furniture tiers for housing quality.
UI: tech tree screen, event/decision popups, relationship and family views, trade screen,
combat alerts.

---

## 12. Current state of the codebase

| Area | Status |
| --- | --- |
| Module `CivSim` with EnhancedInput, AIModule, NavigationSystem, StateTree, UMG | wired in `CivSim.Build.cs` |
| `UMapCameraLibrary` — ortho/perspective toggle | implemented |
| Maps `Openwold`, `Map/Openwold`, `TopDown/Lvl_TopDown` | prototype levels, no gameplay |
| Everything else in this document | not started |
