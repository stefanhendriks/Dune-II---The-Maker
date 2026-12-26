# AI rule files

Words you can use in a rule file such as `resources/bin/brn/SandwormRules.brn` (copied to `bin/brn/` by `create_release`). `EmptyRules.brn` is the brain that does nothing. The `CampaignRules*.brn` files are the rules of the campaign computer player, one per house (`CampaignRulesAtreides.brn`, `...Harkonnen`, `...Ordos`, `...Sardaukar`) with what differs for that house; each loads the rest from `CampaignRulesCommon.brn` with `load_rules()`: rebuild what was destroyed (on the same cell), keep two harvesters (four from mission 6), scout with `scout()` until an enemy is detected, and attack with groups that differ per mission and house. It starts quiet: nothing is rebuilt or scouted for 4 minutes or until the enemy is detected (repairs and defence react at once); the rebuild rule (one `rebuild_lost()` with the structures in the order to rebuild them) waits in `AwakeCommon.brn`, which `CampaignRulesCommon.brn` loads with a `ONCE` rule when that moment comes, and harvesters, attack groups and the death hand wait for the enemy to be detected. `cPlayerBrainRules` runs them for the computer players of a campaign mission (it takes the file of the player's house, Atreides for a house without one). `SkirmishRules.brn` runs in the skirmish brain (`cPlayerBrainSkirmish`), next to its own code, except in the end game (no construction yard left): what it does, the code no longer does. So far that is the rest at the start and ordering units from the starport. `SkirmishRulesAtreides.brn`, `...Harkonnen`, `...Ordos` and `...Sardaukar` each are a whole skirmish computer player in rules, one per house (build order, economy, upgrades, army, attack, defence, death hand), close to what the skirmish brain does; `cPlayerBrainRules` runs the file of the player's house (Atreides for a house without one) for the computer players of a skirmish, unless the game is started with `-norules`: then they run the old campaign brain. `SteeringRules.brn` is the first file with global state: `power_crisis`, `economy_crisis` and `tech_phase` (0 to 3) as variables, set and cleared by rules, and read by a few rules of its own. New to the language? Start with the small [examples](ai-rules-examples.md). The parser is `src/context/AIRulesLoader.cpp`: when you add a word there, add it here.

## Where the files are

The game reads the rule files from the `brn/` folder of the rules directory (`units.ini` and the other INI rules are in its `ini/` folder). The rules directory is the one given with `-game` or the `RulesDirectory` setting, by default the directory the game runs in. A mod that uses its own rules directory brings all rule files with it, in the same two folders.

## Layout

- The file has the sections `[Meta]`, `[StateVariables]`, one `[SquadTemplate: <name>]` per squad template and one `[Rule: <name>]` per rule (a file may have none of the last two). Any other section is an error. Rule names must be unique.
- In a rule, one `KEY value` line per key, without `=`. Only `[Meta]` and `[StateVariables]` have `name = value` lines.
- A line starting with `;` or `#` is a comment (only on its own line).
- Words in capitals belong to the language: `WHEN`, `DO`, `PRIORITY`, `WEIGHT`, `COOLDOWN`, `THROTTLE`, `ONCE`, `SQUAD`, `FOR`, `IN`, `AND`, `OR`, `NOT`, `SET`, `TO`, `IS`, `TRUE`, `FALSE`, `RANDOM_CELL`, `ENEMY`, `ENEMY_STRUCTURE`, `ENEMY_UNIT`, `EACH_TEMPLATE`, `THIS_SQUAD`.
- Lower case with `()` is a function, also without an argument; the `(` follows the name directly (`idle ()` is an error). Lower case without `()` is a variable.
- All words are case sensitive.
- A name given twice in `[StateVariables]` or `[Alarms]` is a loading error.
- The game does not start when a rule has an unknown word, a missing or double key, or uses a variable that is not in `[StateVariables]`.

## [Meta] (required)

| Name | Meaning |
|---|---|
| `name` | Name of this set of rules, such as `"Sandworm Classic"`. Shows up in the log. |

## [Alarms] (optional)

One `<alarm> = <brain ticks>` line per [alarm variable](#alarm-variables): how long it stays on when no rule handles it, a whole number of at least 1 (a brain tick is 100 ms). An alarm without a line stays on for 300 ticks (30 seconds). `alarm_ticks_left()` counts down from this number. Names that are no alarm are an error.

```ini
[Alarms]
base_attacked = 100
```

## [StateVariables]

One `<variable> = <value>` line per variable, the value being `TRUE`, `FALSE`, a whole number or a function that is not about a worm: `worm_count()`, `desired_worms()` or one about the player (taken once, when the game starts). Functions about a worm are not possible here. Every variable a rule reads or sets is listed here. The section can be left out when there are no variables.

## Rule keys (all required)

| Key | Meaning |
|---|---|
| `WHEN` | One or more conditions, joined with `AND` (all of them must hold) or `OR` (one side must hold). `NOT`, `OR` and parentheses: see below. |
| `DO` | One action. |
| `PRIORITY` | Whole number, fixed for the rule: higher goes first. Among rules that are not about a worm, rules of the same `PRIORITY` are rolled by `WEIGHT`, see below. A worm gets one order per tick, from the first rule that matches (equal numbers: file order). `PRIORITY` only orders the rules inside one queue, see [Building queues](#building-queues): a rule never beats a rule of another building. See [Action channels](#action-channels). |
| `WEIGHT` | Optional, only for rules that are not about a worm: a whole number, or numbers and functions about the player added (`+`), subtracted (`-`) and multiplied (`*`, goes before `+` and `-`), for example `20 + 5 * count_unit(TRIKE)`. It is worked out every brain tick and counts as 1 to 100: 1 when left out, below 1 is 1, above 100 is 100. Among the due rules of the same `PRIORITY` each goes first with a chance of its `WEIGHT` out of the total of the weights of those rules. See [Choosing between rules](#choosing-between-rules). |
| `SQUAD` | Only for the actions about a squad, where it is required: `assign_unit()`, `release_squad()`, `select_squad_target()`, `move_squad()`, `train_missing_unit()` and `assign_missing_unit()`; optional for `recall_damaged_units()` and `send_to_threat()`. The value is the number of the squad the action is about, or the name of a squad template. `SQUAD EACH_TEMPLATE` is explained under [Squad templates](#squad-templates). |
| `COOLDOWN` | Of a rule that is not about a worm: `<ticks>`: after the rule did its action it is not checked at all for this many brain ticks (a tick is about 100 ms; 0 means it is checked again next tick). The first action is not waited for. `<ticks> TO <ticks>`: a random wait in that range. Of a rule about a worm: the rule is checked once every this many ticks (0 and 1 mean every tick). |
| `THROTTLE` | Optional, for rules that are not about a worm (on a rule about a worm the line is accepted and ignored: such a rule has a throttle of 0): `<ticks>`. When the conditions did not hold, or they held but the action did nothing (the player can not build it now, the channel was taken), the rule is not checked at all for this many ticks. This saves CPU for a rule that rarely applies. No line (or 0) means it is checked every tick. The start of the rules is staggered: a rule first rests a random number of ticks below its `THROTTLE` (`THROTTLE 2`: 0 or 1), so the checks do not all fall in the same tick. Use `THROTTLE` only for rules that do not compete with others: while a rule is throttled, a rule of a lower `PRIORITY` can act before it, so a throttled high-priority rule can be overtaken. Rules for one building share the wait while that building is busy, with the lowest `THROTTLE` of them, see [Building queues](#building-queues). The modder sets the values in the rule file, the engine has none of its own. An action without a case where it does nothing (`SET`, `pause()`, ...) counts as done and uses the `COOLDOWN`. |
| `ONCE` | Optional line without a value. The rule is removed from the running rules at the end of the tick in which it did its action, so it is never checked again. An action that did nothing (another rule took the channel, the player can not train or build it now, `load_rules()` could not read its file) does not count: the rule stays. A rule about a worm does its action for every worm that matches in that tick and is removed after it; a worm that matches later gets nothing. Every copy of a `FOR` rule is a rule of its own, so each is removed after its own action. `load_rules()` with a file that holds the rule brings it back (also after it was removed), see example 30. |
| `FOR` | Optional: `FOR <variable> IN <item>, <item>, ...`. The rule is written once for every item, in the order of the list, as if you had copied it: `$<variable>` in the name of the rule, in `WHEN` and in `DO` is replaced by the item. The variable is lowercase letters, digits and `_`, starting with a letter. One `FOR` per rule; the expanded names must differ, so put `$<variable>` in the name and list every item once; items have no spaces and no empty item is allowed; any other `$name` in the rule is an error. Not combined with `SQUAD EACH_TEMPLATE` yet. |

```
[Rule: Rebuild $s]
FOR s IN PALACE, WINDTRAP, SILO
WHEN 0 < lost_structure_count($s) AND construction_yard_idle() AND can_afford_entity($s)
DO build_structure($s)
PRIORITY 1
COOLDOWN 0
```

This is the same as three rules, `Rebuild PALACE`, `Rebuild WINDTRAP` and `Rebuild SILO`, in that order.

## Choosing between rules

For the rules that are not about a worm, the highest `PRIORITY` goes first. Rules of the same `PRIORITY` are not taken in file order: they are rolled every brain tick, and a rule's chance to go first is its `WEIGHT` out of the total. The first rule of that order that is due and can act takes the channel, so among the rules that are due the chance is proportional to the `WEIGHT` as well: with three due rules of weight 50, 10 and 20 they go first in 62.5%, 12.5% and 25% of the ticks (a rule that is not due takes no part). A rule that is alone on its `PRIORITY` needs no roll.

```ini
[Rule: Windtrap]
WHEN construction_yard_idle()
DO build_structure(WINDTRAP)
PRIORITY 1
WEIGHT 30
COOLDOWN 0
```

A `WEIGHT` can follow the game, so a rule becomes more likely when it matters more: `WEIGHT 20 + 10 * count_unit(HARVESTER)` makes the rule go first more often with more harvesters. Put spaces around `+`, `-` and `*`. Only numbers and functions about the player are allowed (not variables, not functions about a worm); `PRIORITY` stays a plain number.

When rules of one `PRIORITY` must go in a fixed order, give them different priorities.

## NOT, OR and parentheses

`NOT <condition>` holds when the condition does not. It works on any condition below, comparisons included, and only on the one right after it (`NOT waiting() AND idle()` is "not waiting, and idle").

Parentheses group conditions and can be nested. A group holds when all of its conditions do, so `NOT (waiting() AND idle())` is "not both waiting and idle". `(NOT waiting()) AND idle()` is the same as without the parentheses. `NOT NOT` is not allowed.

`<conditions> OR <conditions>` holds when one of the sides does. `AND` binds stronger than `OR`: `a() AND b() OR c()` is `(a() AND b()) OR c()`, so use parentheses for `a() AND (b() OR c())`. `attack_unit()` needs `unit_within()` on every side of an `OR`.

## Conditions about a worm

| Condition | Meaning |
|---|---|
| `idle()` | The worm has nothing to do. |
| `waiting()` | The worm is pausing. |
| `no_free_cell()` | No cell to move to was found. |
| `ready_to_hunt()` | The worm is idle and due to look for food (not for a while after eating). |
| `unit_within(<cells>)` | A unit the worm can eat is at most this many cells away: ground unit, other team, not a worm, on sand. Once per rule. |

## Comparisons (also conditions)

Written as `<expression> <operator> <expression>`, with spaces around the operator. An expression is a value, or values with arithmetic, see [Arithmetic](#arithmetic).

The functions about a worm above are also values (`TRUE` or `FALSE`): `idle() IS TRUE` is the same as `idle()`, and `idle() IS FALSE` the same as `NOT idle()`.

| Operator | Meaning |
|---|---|
| `<` | Left is smaller than right. |
| `>` | Left is bigger than right. |
| `IS` | Left and right are the same. |

## Arithmetic

Wherever a comparison or `SET` takes a value, it takes an expression: values with `+`, `-` and `*` between them, and parentheses.

```ini
[Rule: Rich]
WHEN money() > count_building(REFINERY) * 500
DO SET score TO score + 5
PRIORITY 1
COOLDOWN 10
```

- The operators are words of their own: put spaces around `+`, `-` and `*`. `5 - 3` is a subtraction, `-3` a negative number.
- `*` goes before `+` and `-`; the rest goes from left to right (`10 - 2 - 3` is 5). Parentheses go first.
- Whole numbers only, there is no division. `TRUE` is 1 and `FALSE` is 0. A result that does not fit in a whole number (about 2 billion) is cut off to the biggest or smallest one.
- Operands are numbers, variables, `worm_count()`, `desired_worms()` and functions about the player. A function about a worm (`idle()`) can not be used in arithmetic.
- A variable that was never set makes the whole expression empty: a comparison with it does not hold and a `SET` does nothing. Variables listed in `[StateVariables]` are always set.
- Parentheses before a comparison belong to it when an operator follows the closing one: `(money() + 200) > 1000` is a comparison, `(money() > 1000 AND idle())` is a group of conditions.
- `WEIGHT` has its own, smaller form (numbers and functions about the player only, no parentheses) and is not changed.

## Values

| Value | Meaning |
|---|---|
| `worm_count()` | Amount of sandworms alive. |
| `desired_worms()` | Amount of worms of the scenario or the skirmish setup. Can not be changed. |
| a function about a worm | `TRUE` or `FALSE`, such as `idle()` or `unit_within(16)`. |
| a function about the player | A number, see below. |
| `TRUE` | The same as 1. |
| `FALSE` | The same as 0. |
| a whole number | Itself. |
| a variable | What was last set. |

## Functions about the player

For the brain of a player (`cPlayerBrainRules`, and the skirmish brain for `SkirmishRules.brn`). They are numbers, so use them in a comparison or after `SET <variable> TO`. The TRUE or FALSE ones can also be a condition on their own, with or without `NOT`. In the sandworm rules they are all 0.

| Function | Meaning |
|---|---|
| `money()` | Credits the player can spend. |
| `reserved_money()` | Credits kept aside by [`reserve_money()`](#actions), 0 when none. `money()` still counts them. |
| `spice_capacity_ratio()` | How full the spice storage is, a whole number from 0 to 100 (rounded down): the player's credits against what refineries, silos and the construction yard can hold. 100 when there are more credits than fit, 0 without any storage. |
| `power_balance()` | Power produced minus power used; negative when short. |
| `spice_within_radius(<cells>)` | Amount of spice cells (spice hills included) at most this many cells from a refinery, measured from its top left cell. A cell near two refineries counts once. Distance only: it does not check that a harvester can get there, and unexplored spice counts too. |
| `idle_harvester_count()` | Harvesters on the map that do not drive, do not attack and do not stand on spice. One waiting for a Carry-All counts too; one inside a refinery or being carried does not. |
| `army_size()` | Living units of the player that can attack units or air units. Harvesters, Carry-Alls, the MCV and the like do not count. |
| `idle_army_count()` | The units of `army_size()` that stand still, can move and are in no mission or squad. |
| `game_time()` | Brain ticks (100 ms each, so 10 a second) since the brain of the player started, 1 in the first tick. It is the time the brain has been thinking, not the clock of the game: `game_time() > 6000` is "after ten minutes". |
| `mission_level()` | The campaign mission being played, 1 up to and including 9. 0 in skirmish. It is settled when the rules are loaded: a rule that can never hold in this mission is left out, and a condition that always holds is not checked again (rules with a function about a worm keep their conditions). |
| `count_building(<structure>)` | Structures of this type that the player has. |
| `count_unit(<unit>)` | Living units of this type that the player has. |
| `construction_yard_idle()` | TRUE when there is a construction yard and its one building queue is empty: nothing being built, waiting to be placed or upgrading. |
| `is_building_structure(<structure>)` | TRUE when the construction yard is building it, or it waits to be placed. |
| `factory_idle(<factory>)` | `BARRACKS`, `WOR`, `LIGHTFACTORY`, `HEAVYFACTORY` or `HIGHTECH`. TRUE when the player has one, and its production line is empty and not upgrading. The five lines produce side by side. |
| `is_training_unit(<unit>)` | TRUE when a factory is producing it or has it queued. A starport order does not count. |
| `lost_structure_count(<structure>)` | Structures of this type of the player that were destroyed and are not rebuilt yet. A structure counts as rebuilt when a new one stands on the cell of the destroyed one. Only structures placed while the brain was running are remembered. |
| `power_drain(<structure>)` | The power a structure of this type drains, as `PowerDrain` in `structures.ini` (a windtrap 0, a palace 80). Compare it with `power_balance()` to see whether the player has the power for it: `power_balance() < power_drain(PALACE)`. |
| `has_lost_structure()` | TRUE when the player has any destroyed structure that is not rebuilt yet: `lost_structure_count()` is 1 or more for some type. Use it in front of `rebuild_lost()`. |
| `structure_awaiting_placement(<structure>)` | TRUE when the construction yard has finished a structure of that type that is not placed yet: `structure_awaiting_placement(WINDTRAP)`. The structure is required (there is no form without one): two structures can be finished at the same time, so a rule names the one it places, one rule per type (`FOR` writes them). |
| `placement_blocked()` | TRUE when a structure waits to be placed, it has no cell (no destroyed structure to replace) or the cell of the destroyed structure it replaces is no good (terrain, a structure, a unit of someone else or a unit that can not move is in the way), and no other cell is found either (the cells `place_structure()` and `place_new_structure()` pick from). Use it for `cancel_structure()`. |
| `squad_size(<number or template>)` | Units in the squad with that number, or of that template. A squad is the group of units a rule gathers with `assign_unit()`; a unit is in one squad at most, and leaves it when it dies, is taken over or finds no path. |
| `squad_size(<number or template>, <unit>)` | The units of that type in the squad: `squad_size(2, TANK)`. |
| `idle_unit_count(<unit>)` | Units of that type that stand idle, can move and are in no squad: the ones `assign_unit()` can take. |
| `unassigned_unit_count(<unit>)` | Living units of that type that the player has and that are in no squad, whatever they are doing. Unlike `idle_unit_count()` it also counts units that are busy or can not move, so it is never smaller. |
| `enemy_detected()` | TRUE once the player has seen an enemy unit or structure, or an enemy has seen something of the player (sandworms do not count). It stays TRUE. |
| `enemy_base_found()` | TRUE while the player has explored a structure of an enemy that still stands (walls and slabs do not count). FALSE again when all it has seen is destroyed. Use it to keep scouting until there is a base to attack. |
| `squad_has_target(<number or template>)` | TRUE when the squad has a target. |
| `squad_arrived(<number or template>)` | TRUE when an idle unit of the squad is within 4 cells of its target, or a moving one within 2. |
| `squad_complete(<template>)` | TRUE when the squad of the template has every unit of its composition. See [Squad templates](#squad-templates). |
| `squad_missing_idle(<template>)` | TRUE when the squad lacks a unit, and an idle unit of the type that is missing next can join it (as `idle_unit_count()` counts them). |
| `squad_missing_training(<template>)` | TRUE when the squad lacks a unit, and the type that is missing next is being produced or is queued (as `is_training_unit()` says). |
| `can_assemble_squad(<template>)` | TRUE when the units that are in no squad (as `unassigned_unit_count()` counts them) cover every unit of the composition of the template. The units already in the squad are not counted. |
| `can_afford_entity(<structure or unit>)` | TRUE when the player has the credits for it, not counting those [reserved](#actions) for something else, and the tech tree offers it now. A busy queue does not matter. |
| `can_build_entity(<structure or unit>)` | TRUE when the tech tree offers it now: the player has what it needs (structures, upgrades). Credits and queues do not matter, so a rule can tell "not enough money" (`can_afford_entity()` is FALSE) from "not available yet". |
| `special_available(<special>)` | TRUE when the palace of the player offers the special: `SABOTEUR`, `FREMEN` or `DEATHHAND`. Which one the palace offers depends on the house. It is FALSE without a palace. |
| `special_ready(<special>)` | TRUE when the special is made and waits for a target. It stays TRUE until the special is used. |
| `build_time(<unit>, <percent>)` | That percentage of the time building one takes right now, in brain ticks (100 ms each): `build_time(TANK, 125)`. More factories make it shorter. 0 while the tech tree does not offer the unit. |
| `upgrade_available(<structure or unit>)` | TRUE when an upgrade is on offer that grants the structure or unit. It is FALSE when the player can build it already, when the upgrade was applied, or when the upgrade itself is not offered yet. Credits do not matter. |
| `upgrade_available(<upgrade>)` | TRUE when that upgrade is on offer: not applied yet and not in progress. Credits do not matter. It is FALSE while the structure that takes the upgrade is busy building something. `<upgrade>` is named as for [`start_upgrade()`](#actions). |
| `is_upgrading(<upgrade>)` | TRUE while the upgrade is in progress. |
| `upgrade_applied(<upgrade>)` | TRUE when the upgrade is done. It stays TRUE, also when the structure is destroyed later. |
| `starport_accepts_orders()` | TRUE when the player has a starport and it takes a new order: no order is being delivered. |
| `alarm_ticks_left(<alarm>)` | Brain ticks (100 ms each) that an [alarm variable](#alarm-variables) stays on when no rule handles it: the full duration (300 unless [Alarms] says otherwise) right after it was raised, counting down to 0. 0 when the alarm is off. `<alarm>` is `base_attacked`, `harvester_attacked`, `unit_attacked`, `structure_decayed`, `constyard_attacked`, `repair_attacked` or `enemy_near_base`. |
| `alarm_ticks_since(<alarm>)` | Brain ticks (100 ms each) since an [alarm variable](#alarm-variables) was last raised: 1 in the first brain tick after the hit, then counting up. Unlike `alarm_ticks_left()` it does not care whether a rule cleared the alarm or it timed out, so it answers "was the base hit in the last 5 seconds" (`alarm_ticks_since(base_attacked) < 50`) for any number of rules, none of which has to clear anything. 1000000 when the alarm was never raised (and when it is that long ago), so such a comparison does not hold. `<alarm>` is as for `alarm_ticks_left()`. |
| `chance(<least>, <most>)` | A random whole number from the first number to the second, both included: `chance(1, 100)`. The first may not be above the second. A new number every time it is asked, so keep it in a variable (`SET roll TO chance(1, 100)`) when several rules must share one roll. Also works in the sandworm rules. |

Structures and units are named as in `structures.ini` and `units.ini`. The structures are `CONSTYARD` (the construction yard), `WINDTRAP`, `REFINERY`, `SILO`, `RADAR`, `BARRACKS`, `WOR`, `LIGHTFACTORY`, `HEAVYFACTORY`, `HIGHTECH`, `REPAIR`, `IX`, `PALACE`, `STARPORT`, `TURRET`, `ROCKETTURRET`, `SLAB`, `4SLAB` and `WALL`.

The game takes the credits while an item is being built, not when it is started. A reservation therefore only stops new spending: what is in production already keeps paying, so `money()` can drop below `reserved_money()`.

## Actions

| Action | Meaning |
|---|---|
| `move_to_random_sandworm_cell()` | The worm moves to a random cell for sandworms. Nothing happens when none is found. |
| `die()` | The worm disappears. |
| `attack_unit()` | The worm attacks the nearest unit of `unit_within()`, which the rule must demand: `unit_within(16)` or `unit_within(16) IS TRUE`, not inside a `NOT` and not compared with a variable or function. |
| `create_worm()` | A new sandworm appears on a random cell, up to two per wait while the conditions still hold. Only with comparisons in `WHEN`. |
| `train_unit(<unit>)` | Puts the unit in the queue of its factory (not a starport order). Nothing happens when the player can not build it now (no factory, not offered, not enough credits). To train one at a time, the rule asks `factory_idle()` and `can_afford_entity()` itself. |
| `build_structure(<structure>)` | Puts the structure in the queue of the construction yard. Nothing happens when the player can not build it now. A finished structure waits until `place_structure()`. |
| `rebuild_lost(<structure>, <structure>, ...)` | Puts the first structure of the list in the queue of the construction yard that is lost (`lost_structure_count()` is 1 or more) and that the credits pay for now (`can_afford_entity()`), so the order of the list is the order of the rebuilding, and a later structure still starts while an earlier one is too expensive. One structure per call. A structure that is lost but too expensive is skipped, and so is one the player can not build now (a structure it needs is gone); when none starts nothing happens and the rule is due again next tick. At least one structure, each named once, as in `structures.ini`. Put `has_lost_structure() AND construction_yard_idle()` in `WHEN`; a finished structure waits until `place_structure()`, like after `build_structure()`. It is the same as one `build_structure()` rule per structure with `0 < lost_structure_count() AND can_afford_entity()`, except that the order is the list and not `PRIORITY` (equal numbers there were rolled by `WEIGHT`). |
| `place_structure()` | Places the structure that waits to be placed, on the cell of the destroyed structure of its type that was destroyed first (see `lost_structure_count()`). When units of the player stand on that cell, the idle ones move 3 cells away and it is tried again next time. When the cell is no good for another reason, the structure is placed on another cell next to a structure of the player, and that cell becomes the one the destroyed structure is rebuilt on. Nothing happens when there is no such cell, or when the game has no room for another structure; it is tried again next time. |
| `place_new_structure(<structure>)` | Places the structure that waits to be placed, when it is of that type, on a new cell: one next to a structure of the player where it fits (terrain and other structures decide; units of the player on it do not). Units of the player on that cell: the idle ones move 3 cells away and it is tried again next time. For a structure that replaces none, like the first windtrap of a base; `place_structure()` is for a destroyed one. Nothing happens when nothing of that type waits, there is no cell, or the game has no room for another structure. |
| `cancel_structure()` | Gives up the structure that waits to be placed: it leaves the building list and its credits come back. When it replaces a destroyed structure, that one is not rebuilt anymore. Nothing happens when none waits. Meant for `WHEN placement_blocked()`. |
| `assign_unit(<unit>)` | An idle unit of that type that can move and is in no squad joins the squad of the rule (`SQUAD`). Nothing happens when there is none. |
| `release_squad()` | The units of the squad are free again, and the squad forgets its target. |
| `select_squad_target(RANDOM_CELL)` | The squad gets a random cell of the map as its target, not near the border. |
| `select_squad_target(ENEMY)` | The squad gets a visible enemy unit or structure as its target (no allies, no sandworms or aircraft). Whether a unit or a structure is looked for first, and which one of them is picked, is random, with the chances of the `[MISSIONS]` attack values in `AI.ini`. Nothing happens when no enemy is visible. The target is dropped when that enemy is destroyed or taken over, so `squad_has_target()` turns FALSE and the rule picks a new one. |
| `select_squad_target(ENEMY_STRUCTURE)` | As `select_squad_target(ENEMY)`, but the target is always a visible enemy structure, such as for the saboteur. |
| `select_squad_target(ANY_ENEMY)` | As `select_squad_target(ENEMY)`, but the enemy does not have to be visible. For the end game, when everything left goes for the enemy. |
| `train_missing_unit()` | Like `train_unit()` for the type that the squad of the template lacks next. Only with a `SQUAD` that is a template. Nothing happens when the squad is complete, or when the unit can not be trained now. |
| `assign_missing_unit()` | Like `assign_unit()` for the type that the squad of the template lacks next. Only with a `SQUAD` that is a template. Nothing happens when the squad is complete, or when no such unit is idle. |
| `order_from_starport(<unit>)` | Orders the unit from the starport and pays its starport price, as a human order does; a frigate delivers it. Nothing happens when the starport does not accept orders, does not offer the unit, or the player can not pay for it. |
| `start_upgrade(<upgrade>)` | Starts the upgrade, as a human does from the upgrade list of a structure. `<upgrade>` is a section name of `upgrades.ini`: `CONSTYARD_SLAB4`, `CONSTYARD_RTURRET`, `LIGHTFCTRY_QUAD`, `HEAVYFCTRY_MVC`, `HEAVYFCTRY_LAUNCHER`, `HEAVYFCTRY_SIEGETANK`, `HEAVYFCTRY_SONICTANK`, `HEAVYFCTRY_DEVIATOR`, `HEAVYFCTRY_DEVASTATOR`, `HITECH_ORNI`, `WOR_TROOPERS`, `WOR_SARDAUKARS`, `WOR_SARDAUKAR` or `BARRACKS_INFANTRY`. Every upgrade the game has is one of these (they grant a structure or a unit); a mistyped name is a loading error. Nothing happens when the upgrade is not on offer (a prerequisite is missing, it was applied already, the house does not get it), its structure is busy building something or already upgrading, or the player has fewer credits than its cost. It has no channel: upgrades of different structures can run side by side, and a rule that does nothing is due again next tick. |
| `launch_special(<special>)` or `launch_special(<special>, <target>)` | Fires the death hand once it waits for a target (see `special_ready()`): `<special>` is `DEATHHAND`. `<target>` is `ENEMY` (the default: a visible enemy structure, else a visible enemy unit), `ENEMY_STRUCTURE`, `ENEMY_UNIT`, or a cell of the map: a whole number or a variable, such as `threat_cell`. No allies, sandworms or aircraft. Which enemy is picked is random. `SABOTEUR` and `FREMEN` are a loading error: they wait for no target, they arrive by themselves once the palace has made them. Nothing happens when no such enemy is visible or the cell is not on the playable map. As with a human launch, the death hand can land a few cells off. |
| `scout()` or `scout(<unit>)` | The engine picks one unit and lets it explore: a free, idle unit of the type you name, such as `DEVASTATOR`, or without one of the kind the campaign scouts with for this house (trike, quad or raider). Every type has its own scout. It goes to a random cell that is still dark (never explored, away from the map border); once that cell is explored or the unit has stopped, the next time the rule runs sends it to another one. It does not break off an attack. While it scouts no squad can claim it. Nothing happens while it is on its way, when there is no such unit (train one first), or when no dark cell is left, which frees the unit. The rule must keep running for the scout to go on. |
| `reserve_money(<amount>)` or `reserve_money(<structure or unit>)` | Keeps credits aside, to save up for something expensive: the actions that spend (`train_unit()`, `train_missing_unit()`, `build_structure()`, `start_upgrade()`, `order_from_starport()`) then do nothing unless the credits that are not reserved cover the cost. There is one reservation per player and the last call wins; `reserve_money(0)` ends it. `<amount>` is a whole number, 0 or more, or a variable, and only the rules end it. With a structure or unit its cost is reserved: that item alone may spend it, and the reservation ends when its production starts or it is ordered. When the item can no longer be started (a structure it needs is lost, for example) the reservation stays and keeps holding the credits back, so a rule should end it with `reserve_money(0)`. A rule that keeps reserving it should ask `NOT is_building_structure()` or `NOT is_training_unit()`, or it reserves the cost again while the item is being built. Only rules are held back, not the built-in behaviour of the skirmish AI. |
| `repair_structure(<percent>)` | Starts repairing every structure of the player that is below that percent of its hit points and not being repaired yet. `<percent>` is a whole number or a variable. Repairing costs credits while it runs, also those kept aside by `reserve_money()`: ask `money()` in `WHEN`. Nothing happens when no structure needs it. |
| `recall_damaged_units(<percent>)` or `recall_damaged_units(<percent>, <percent near a fight>)` | Sends the units that are below that percent of their hit points to a repair facility; they leave their squad and are not given back to it. `<percent>` is a whole number or a variable. With a `SQUAD` line only the units of that squad. With a second percent, a unit that has a friendly unit fighting near it (within 3 cells, `RepairRecallSiegeRadius` in `AI.ini`) is only sent when it is below that one, so it soaks up damage a bit longer. Infantry and aircraft are not repaired. Nothing happens without a repair facility or a damaged unit. |
| `send_to_threat(<cell>, <count>)` | Sends up to `<count>` idle units that can fight, nearest first, to attack-move to `<cell>`, such as `threat_cell`; both are whole numbers or variables. With a `SQUAD` line they are units of that squad, else any idle unit of the player, also one that waits in a squad. When an enemy aircraft is on the cell, only units that can hit aircraft go there. When an enemy on the ground that is no infantry is on the cell, the idle harvesters within its range drive home. Nothing happens when no unit can be ordered. |
| `eject_repairing_units(<cell>)` | The units in a repair facility that can hit the enemy unit on `<cell>` (such as `threat_cell`) leave it and attack that unit. A minute after their fight they go back to be repaired, and until then `recall_damaged_units()` leaves them alone. Nothing happens when no enemy unit is on the cell or no unit in repair can hit it. |
| `set_repair_rate(<percent>)` | How fast the repair facilities repair the units of the player: 100 is normal, 200 twice as fast, a repaired hit point costs the same. `<percent>` is a whole number of 1 or more, or a variable; above 1000 counts as 1000. The last call wins. Structures are not affected. How much one repair step restores is `FixPoints` of the unit in `units.ini` (3 when left out; more is also cheaper per hit point, one step costs 1 credit). |
| `load_rules("<file>")` | Reads the rule file while the game runs and adds its rules to the running ones. The file is read when the action runs (edit it while the game is on), from the rules directory, like the other rule files. A rule with the same name as a running rule replaces it and starts its `COOLDOWN` again; this is the only way a running rule goes away. All other rules, their cooldowns, and all variables stay as they are. The loaded rules start in the next tick. The `[StateVariables]` of the file are added too (a variable that has a value keeps it), and the file must list the variables it uses itself. `[Meta]` and `[Alarms]` of the file are ignored, and the file can not have a `[SquadTemplate]`. A file with an error, or that is missing, is written to the log, changes nothing, and the rule waits 100 brain ticks before it tries again. A rule that loads does it again after every `COOLDOWN` (or `THROTTLE` after a failed load): guard it with a variable that the loaded file sets, in a rule with a higher `PRIORITY` than the one that loads (else it still loads once more in the next tick), see example 29: `WHEN enemy_detected() AND combat_loaded IS FALSE DO load_rules("Combat.brn")`. |
| `pause(<ticks>)` | From the next brain tick on, the brain checks no rule for that many ticks (about 100 ms each), and no `COOLDOWN` or `THROTTLE` counts down; then it goes on. The rules after it in this tick still run; when one of them pauses too, the last `pause()` decides the length. Variables still get their start value during a pause. `<ticks>` is a whole number, 0 or more, or `chance(<least>, <most>)` with a least of 0 or more: `pause(chance(0, 24))`. A rule that pauses once only needs a variable that a second rule sets in the same tick, see `SkirmishRules.brn`. |
| `move_squad()` | The idle units of the squad go to its target, or attack it when it is an enemy. Nothing happens without a target, or when no unit is idle. |
| `SET <variable> TO <expression>` | Gives the variable a value: `TRUE`, `FALSE`, a whole number, a variable, a function, or arithmetic of them: `SET score TO score + 5`. |

## Action channels

Every action belongs to a channel: what it occupies. A rule file never names it. Rules on different channels do not block each other.

| Channel | Limit | Actions |
|---|---|---|
| construction | the one building queue | `build_structure()`, `rebuild_lost()`, `place_structure()`, `place_new_structure()`, `cancel_structure()`. One per tick: when several rules are due, the one with the highest `PRIORITY` goes first and the others wait for the next tick. A rule whose action does nothing (the player can not build it now, nothing to place) does not take the channel: the next rule goes, and the rule gets its `THROTTLE` (no `COOLDOWN`), so it is due again after that many ticks, next tick without a `THROTTLE`. |
| production | the factories | `train_unit()`, `train_missing_unit()` |
| starport | one order per tick | `order_from_starport()`. As construction: the rule with the highest `PRIORITY` goes first, and one whose action does nothing does not take the channel. So rules for several units with falling priorities order the first one that can be ordered. |
| tactical | one order per tick for the same worm or squad | `move_to_random_sandworm_cell()`, `die()`, `attack_unit()`, `move_squad()` (one order per tick for a squad) |
| blackboard | none | `SET` |

So a `SET` rule about a worm does not take that worm's order away: every one that matches runs. `create_worm()`, `assign_unit()`, `assign_missing_unit()`, `release_squad()`, `select_squad_target()`, `launch_special()`, `scout()`, `reserve_money()`, `repair_structure()`, `recall_damaged_units()`, `send_to_threat()`, `eject_repairing_units()`, `set_repair_rate()`, `pause()` and `load_rules()` have no channel.

## Building queues

A rule that builds or trains something waits for a building. The engine takes the building from the action, a rule file never names it, and every rule is in one queue:

| Queue | Rules | Money and tick order |
|---|---|---|
| general | everything that is not in a queue below: `SET`, squads, `reserve_money()`, `start_upgrade()`, `launch_special()`, `scout()`, repairing, loading, a unit that has no factory in this list | first |
| construction yard | `build_structure()`, `rebuild_lost()`, `place_structure()`, `place_new_structure()`, `cancel_structure()` | second |
| heavy factory, light factory, WOR, barracks | `train_unit()` of a unit that the sidebar lists with that factory; `train_missing_unit()` goes in the queue of the unit it would train at the start of the tick (the queue is fixed for the tick) | in this order |
| hi-tech | `train_unit()` of a unit of the hi-tech list (ornithopter, carry-all) | after the factories |
| starport | `order_from_starport()` | last |

The queues are walked one after the other in this order, once per tick. In a queue the rules go by `PRIORITY` (and `WEIGHT`), as always. So `PRIORITY` does not decide between buildings: a rule for the barracks at `PRIORITY` 100 does not go before a rule for the construction yard at `PRIORITY` 1. A `SET` rule of the general queue goes before all the others, so a rule of another queue can read in the same tick what it set. The credits are handed out in the same order: what a queue started in this tick counts as spent (`money()` is lower by its price for the queues after it, and so is what they may spend), because the credits of a started item are paid step by step while it builds.

While the building of a queue is busy (the construction yard, or a factory with an item in its list or an upgrade) or the player does not have it at all, none of the rules that start something in it can do anything, so none is evaluated until the building is idle. The first one that is due finds this out, and then the whole queue waits: every rule of the queue that starts something (`build_structure()`, `rebuild_lost()`, `train_unit()`, `train_missing_unit()`) is not checked for the lowest `THROTTLE` of the queue (the rule that found the building busy waits exactly that, the others at least that, or what they had left if that is more). The same happens in the tick that a rule of the queue starts something: it has its `COOLDOWN`, the others wait as above. The `WHEN` of the other rules is not even read while the building is busy. A rule that fails for its own reason (not enough credits, the unit is not on offer, the credits reserved by `reserve_money()`) does not stop the queue: the next rule of it tries. `place_structure()`, `place_new_structure()` and `cancel_structure()` need a finished structure, not a free yard: they are not stopped by a busy yard, and they do not stop the others. The general queue and the starport (it is checked by the one order per tick) never wait as a whole.

A queue in which a pass checked its rules and none started something sleeps: its rules that start something are not looked at until the first of them would be checked again anyway (the lowest `THROTTLE` of the queue, less when a rule of it still rests for a `COOLDOWN`). Something that can change the answer wakes the queue at once, and its rules that only wait for their `THROTTLE` are checked in the next tick (rules that rest for a `COOLDOWN` keep resting): a structure or unit of the player is finished, lost or hit, a rule file is loaded, or the building of the queue becomes idle. Rising credits do not wake it, so a rule that waits for credits is late by at most its `THROTTLE`.

Rules for the same building share the wait, so a rule file needs no `factory_idle()` in its `WHEN` for this: it only saves checking the same busy building again and again.

## Squad templates

A squad template names the units a squad should have, so rules can call the squad by name instead of by number:

```ini
[SquadTemplate: Harvester_Escort]
composition = TANK:2, TROOPER:2
```

- The name is a letter followed by letters, digits or `_`. It is case sensitive and can not be `THIS_SQUAD` or `EACH_TEMPLATE`.
- `composition` is a list of `<unit>:<count>`, separated by commas: units named as in `units.ini` (so `TANK` or `COMBATTANK`, `SIEGETANK`, `DEVASTATOR`, not `COMBAT_TANK`), a count of at least 1, every unit once. The order is the order in which the units are filled in.
- Use the name where a squad number goes: `SQUAD Harvester_Escort`, `squad_size(Harvester_Escort)`. The template may be anywhere in the file, also below the rules that use it. The loader gives every template a squad number of its own, from 1000 up; squads with a number work as before, but a rule file can not use numbers from 1000 up itself.
- The *next missing* unit type of a squad is the first one in the composition that the squad has fewer of than the composition says. `squad_missing_idle()`, `squad_missing_training()`, `train_missing_unit()` and `assign_missing_unit()` are about that type; once every unit is there, `squad_complete()` is TRUE.
- A template does not make units join on its own: rules do that. The units of a squad that died are filled in again by the same rules.

One set of rules can fill any template. `SQUAD EACH_TEMPLATE` writes a rule for every template of the file (the rule `Fill` below becomes `Fill (Harvester_Escort)` and so on), and `THIS_SQUAD` is the squad of that rule in a function such as `squad_complete(THIS_SQUAD)`. `THIS_SQUAD` needs a `SQUAD` line in the same rule.

```ini
[Rule: Gather]
WHEN squad_missing_idle(THIS_SQUAD)
DO assign_missing_unit()
SQUAD EACH_TEMPLATE
PRIORITY 2
COOLDOWN 0

[Rule: Train]
WHEN NOT squad_complete(THIS_SQUAD) AND NOT squad_missing_idle(THIS_SQUAD) AND NOT squad_missing_training(THIS_SQUAD)
DO train_missing_unit()
SQUAD EACH_TEMPLATE
PRIORITY 1
COOLDOWN 0
```

## Variables

- A name starts with a lower case letter, followed by lower case letters, digits or `_`.
- There is one set of variables for all worms. Every game starts with the values of `[StateVariables]`.

## Alarm variables

Some events are not given to rules. The brain turns them into variables that a rule reads in `WHEN`, so an alarm is just a variable: list it in `[StateVariables]` (start value `FALSE`) to use it. Only the brain of a player (`cPlayerBrainRules`) sets them.

| Variable | Becomes 1 when |
|---|---|
| `base_attacked` | A structure of the player is damaged. |
| `harvester_attacked` | A harvester of the player is damaged. |
| `unit_attacked` | A unit of the player is damaged, a harvester included. |
| `constyard_attacked` | The construction yard of the player is damaged (`base_attacked` turns on too). |
| `repair_attacked` | A repair facility of the player is damaged (`base_attacked` turns on too). |
| `structure_decayed` | A structure of the player loses hit points to decay. It does not set `threat_cell`. |
| `enemy_near_base` | The player sees an enemy unit (no sandworm) near its construction yard (`BaseDefenseRadius` in `AI.ini`). Only set for the skirmish rules. |
| `threat_cell` | Set together with every alarm above that is about an attack: the cell of the attacker when it is a unit that is still there, else the cell that was hit. A cell number. Start value 0 (it means nothing until an alarm is on). It is not cleared with the alarm. |

- Damage from a unit of the same team is no alarm.
- A rule that handled an alarm sets it back to 0 (`SET base_attacked TO FALSE`). The alarm turns 1 again with the next hit.
- An alarm that no rule handled is set to 0 by the brain after 30 seconds (300 brain ticks, or what [Alarms] sets), counted from the last hit, so it does not stay on forever.
- A rule can read how long an alarm will still stay on with `alarm_ticks_left(<alarm>)` (see [Functions about the player](#functions-about-the-player)) and cut it short itself: `WHEN base_attacked IS 1` and `alarm_ticks_left(base_attacked) < 200` then `SET base_attacked TO FALSE`, so the same alarm can fire again without waiting out the 30 seconds. Every alarm has this timer; `threat_cell` has none.
- `alarm_ticks_since(<alarm>)` counts from the last hit and is not touched by clearing the alarm: use it when several rules react to the same event, or for "was hit recently" without a clearing rule.

```ini
[StateVariables]
base_attacked = FALSE
threat_cell = 0

[Rule: Base attack handled]
WHEN base_attacked IS TRUE
DO SET base_attacked TO FALSE
PRIORITY 1
COOLDOWN 0
```

## Rules that are not about a worm

A rule with `DO create_worm()`, `train_unit()`, `build_structure()`, `rebuild_lost()`, `place_structure()`, `place_new_structure()`, `cancel_structure()`, `order_from_starport()`, `start_upgrade()`, `launch_special()`, `scout()`, `reserve_money()`, `repair_structure()`, `recall_damaged_units()`, `send_to_threat()`, `eject_repairing_units()`, `set_repair_rate()`, `pause()` or `load_rules()` (these eighteen do not go with a condition about a worm), or with `DO SET` and no function about a worm (neither in `WHEN` nor after `TO`), runs on its own instead of once per worm. Its `COOLDOWN` starts after its action and its `THROTTLE` after conditions that did not hold or an action that did nothing; while one of them is running the rule is not checked. `PRIORITY` decides the order among these rules, and `WEIGHT` the chance within one `PRIORITY`. They also run when `DisableWormAi` is on; the rules about a worm do not.

## Example

```ini
[Meta]
name = "Panic example"

[StateVariables]
panic_mode = FALSE

[Rule: Panic]
WHEN worm_count() < 2
DO SET panic_mode TO TRUE
PRIORITY 1
COOLDOWN 0

[Rule: Flee]
WHEN idle() AND panic_mode IS TRUE
DO move_to_random_sandworm_cell()
PRIORITY 1
COOLDOWN 1
```
