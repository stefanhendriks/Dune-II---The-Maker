# AI rule files

Words you can use in a rule file such as `resources/bin/SandwormRules.brn` (copied to `bin/` by `create_release`). The parser is `src/context/AIRulesLoader.cpp`: when you add a word there, add it here.

## Layout

- The file has the sections `[Meta]`, `[StateVariables]` and one `[Rule: <name>]` per rule. Any other section is an error. Rule names must be unique.
- In a rule, one `KEY value` line per key, without `=`. Only `[Meta]` and `[StateVariables]` have `name = value` lines.
- A line starting with `;` or `#` is a comment (only on its own line).
- Words in capitals belong to the language: `WHEN`, `DO`, `PRIORITY`, `COOLDOWN`, `AND`, `NOT`, `SET`, `TO`, `IS`, `TRUE`, `FALSE`.
- Lower case with `()` is a function, also without an argument; the `(` follows the name directly (`idle ()` is an error). Lower case without `()` is a variable.
- All words are case sensitive.
- The game does not start when a rule has an unknown word, a missing or double key, or uses a variable that is not in `[StateVariables]`.

## [Meta] (required)

| Name | Meaning |
|---|---|
| `name` | Name of this set of rules, such as `"Sandworm Classic"`. Shows up in the log. |
| `think_interval` | The rules are looked at once every this many brain ticks (a tick is about 100 ms), at least 1. `COOLDOWN` stays in brain ticks; a wait can only end when the brain thinks. |

## [StateVariables]

One `<variable> = <value>` line per variable, the value being `TRUE`, `FALSE` or a whole number. Every variable a rule reads or sets is listed here, except `desired_worms`, which the game gives. The section can be left out when there are no variables.

## Rule keys (all required)

| Key | Meaning |
|---|---|
| `WHEN` | One or more conditions, joined with `AND`. All of them must hold. `NOT` and parentheses: see below. |
| `DO` | One action. |
| `PRIORITY` | Whole number. A worm gets one rule per tick: the highest number that matches (equal numbers: file order). |
| `COOLDOWN` | `<ticks>`: the rule is checked once every this many brain ticks (a tick is about 100 ms; 0 and 1 mean every tick). `<ticks> TO <ticks>`: a random wait in that range, only for rules that are not about a worm. |

## NOT and parentheses

`NOT <condition>` holds when the condition does not. It works on any condition below, comparisons included, and only on the one right after it (`NOT waiting() AND idle()` is "not waiting, and idle").

Parentheses group conditions and can be nested. A group holds when all of its conditions do, so `NOT (waiting() AND idle())` is "not both waiting and idle". `(NOT waiting()) AND idle()` is the same as without the parentheses. There is no `OR`; `NOT NOT` is not allowed.

## Conditions about a worm

| Condition | Meaning |
|---|---|
| `idle()` | The worm has nothing to do. |
| `waiting()` | The worm is pausing. |
| `no_free_cell()` | No cell to move to was found. |
| `ready_to_hunt()` | The worm is idle and due to look for food (not for a while after eating). |
| `unit_within(<cells>)` | A unit the worm can eat is at most this many cells away: ground unit, other team, not a worm, on sand. Once per rule. |

## Comparisons (also conditions)

Written as `<value> <operator> <value>`, with spaces around the operator.

The functions about a worm above are also values (`TRUE` or `FALSE`): `idle() IS TRUE` is the same as `idle()`, and `idle() IS FALSE` the same as `NOT idle()`.

| Operator | Meaning |
|---|---|
| `<` | Left is smaller than right. |
| `IS` | Left and right are the same. |

## Values

| Value | Meaning |
|---|---|
| `worm_count()` | Amount of sandworms alive. Only in comparisons. |
| a function about a worm | `TRUE` or `FALSE`, such as `idle()` or `unit_within(16)`. |
| `TRUE` | The same as 1. |
| `FALSE` | The same as 0. |
| a whole number | Itself. |
| a variable | What was last set. |

## Actions

| Action | Meaning |
|---|---|
| `move_to_random_sandworm_cell()` | The worm moves to a random cell for sandworms. Nothing happens when none is found. |
| `die()` | The worm disappears. |
| `attack_unit()` | The worm attacks the nearest unit of `unit_within()`, which the rule must demand: `unit_within(16)` or `unit_within(16) IS TRUE`, not inside a `NOT` and not compared with a variable or function. |
| `create_worm()` | A new sandworm appears on a random cell, up to two per wait while the conditions still hold. Only with comparisons in `WHEN`. |
| `SET <variable> <value>` | Gives the variable a value: `TRUE`, `FALSE` or a whole number. |

## Variables

- A name starts with a lower case letter, followed by lower case letters, digits or `_`.
- There is one set of variables for all worms. Every game starts with the values of `[StateVariables]`.
- `desired_worms` is the exception: it starts with the amount of worms of the scenario or the skirmish setup. A rule can change it.

## Rules that are not about a worm

A rule with `DO create_worm()`, or with `DO SET` and only comparisons in `WHEN`, runs on its own instead of once per worm. Its `COOLDOWN` only counts while its conditions hold, and `PRIORITY` only decides the order among these rules. They also run when `DisableWormAi` is on; the rules about a worm do not.

## Example

```ini
[Meta]
name = "Panic example"
think_interval = 1

[StateVariables]
panic_mode = FALSE

[Rule: Panic]
WHEN worm_count() < 2
DO SET panic_mode TRUE
PRIORITY 1
COOLDOWN 0

[Rule: Flee]
WHEN idle() AND panic_mode IS TRUE
DO move_to_random_sandworm_cell()
PRIORITY 1
COOLDOWN 1
```
