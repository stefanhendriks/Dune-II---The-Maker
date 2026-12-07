# AI rule files

Words you can use in a rule file such as `resources/bin/SandwormRules.ini` (copied to `bin/` by `create_release`). The parser is `src/context/AIRulesLoader.cpp`: when you add a word there, add it here.

## Layout

- `[Name]` starts a rule. Names must be unique.
- Under it, one `KEY value` line per key. No `=` anywhere.
- A line starting with `;` or `#` is a comment (only on its own line).
- Words are in capitals, variables in lower case. Both are case sensitive.
- The game does not start when a rule has an unknown word, a missing or double key, or reads a variable that no rule sets.

## Keys (all required)

| Key | Meaning |
|---|---|
| `WHEN` | One or more conditions, joined with `AND`. All of them must hold. `NOT` before a condition turns it around. |
| `DO` | One action. |
| `PRIORITY` | Whole number. A worm gets one rule per tick: the highest number that matches (equal numbers: file order). |
| `COOLDOWN` | `<ticks>`: the rule is checked once every this many brain ticks (a tick is about 100 ms; 0 and 1 mean every tick). `<ticks> TO <ticks>`: a random wait in that range, only for rules that are not about a worm. |

## NOT

`NOT <condition>` holds when the condition does not. It works on any condition below, comparisons included, and only on the one right after it (`NOT WAITING AND IDLE` is "not waiting, and idle"). There is no `OR` and there are no parentheses; `NOT NOT` is not allowed.

## Conditions about a worm

| Condition | Meaning |
|---|---|
| `IDLE` | The worm has nothing to do. |
| `WAITING` | The worm is pausing. |
| `NO_FREE_CELL` | No cell to move to was found. |
| `READY_TO_HUNT` | The worm is idle and due to look for food (not for a while after eating). |
| `UNIT_WITHIN <cells>` | A unit the worm can eat is at most this many cells away: ground unit, other team, not a worm, on sand. Once per rule. |

## Comparisons (also conditions)

Written as `<value> <operator> <value>`, with spaces around the operator.

| Operator | Meaning |
|---|---|
| `<` | Left is smaller than right. |
| `IS` | Left and right are the same. |

## Values

| Value | Meaning |
|---|---|
| `WORM_COUNT` | Amount of sandworms alive. Only in comparisons. |
| `TRUE` | The same as 1. |
| `FALSE` | The same as 0. |
| a whole number | Itself. |
| a variable | What was last set. |

## Actions

| Action | Meaning |
|---|---|
| `MOVE_TO_RANDOM_CELL` | The worm moves to a random cell. Nothing happens when none is found. |
| `DIE` | The worm disappears. |
| `ATTACK_UNIT` | The worm attacks the nearest unit of `UNIT_WITHIN`, which the rule must have (without `NOT`). |
| `CREATE_WORM` | A new sandworm appears on a random cell, up to two per wait while the conditions still hold. Only with comparisons in `WHEN`. |
| `SET <variable> <value>` | Gives the variable a value: `TRUE`, `FALSE` or a whole number. |

## Variables

- A name starts with a lower case letter, followed by lower case letters, digits or `_`.
- There is one set of variables for all worms. It starts empty in every game.
- A variable has no value until a rule sets it; a comparison with it does not hold until then (so with `NOT` in front it does).
- `desired_worms` is the exception: it starts with the amount of worms of the scenario or the skirmish setup. A rule can change it.

## Rules that are not about a worm

A rule with `DO CREATE_WORM`, or with `DO SET` and only comparisons in `WHEN`, runs on its own instead of once per worm. Its `COOLDOWN` only counts while its conditions hold, and `PRIORITY` only decides the order among these rules. They also run when `DisableWormAi` is on; the rules about a worm do not.

## Example

```ini
[Panic]
WHEN WORM_COUNT < 2
DO SET panic_mode TRUE
PRIORITY 1
COOLDOWN 0

[Flee]
WHEN IDLE AND panic_mode IS TRUE
DO MOVE_TO_RANDOM_CELL
PRIORITY 1
COOLDOWN 1
```
