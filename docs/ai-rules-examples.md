# AI rule examples

Small example rule files to learn the rule language. Each file teaches one idea and explains every line in comments. They are in `resources/bin/brn/examples/`. Read them in this order. The words are explained in [ai-rules.md](ai-rules.md).

| File | What it teaches |
|---|---|
| `01_first_rule.brn` | The shape of a rule: `WHEN`, `DO`, `PRIORITY`, `COOLDOWN`, `THROTTLE`. Build a windtrap when power is low, and place it. |
| `02_keep_harvesters.brn` | Keep a number of units alive with `count_unit()`, `is_training_unit()`, `factory_idle()` and `NOT`. |
| `03_chance_and_cooldown.brn` | Do something now and then: `chance()` and a random `COOLDOWN <least> TO <most>`. |
| `04_variable_as_state.brn` | A variable as memory: one rule sets a flag, another reads it. Two numbers so the flag does not flip every tick. |
| `05_for_list.brn` | `FOR` writes one rule for every item of a list. |
| `06_priority_and_weight.brn` | Order and chance between rules: `PRIORITY` and `WEIGHT`. |
| `07_rebuild_lost_structures.brn` | Rebuild destroyed structures on the same cell with `lost_structure_count()` and `place_structure()`. Give up with `cancel_structure()`. |
| `08_scout_with_a_squad.brn` | Squads: gather a unit with `assign_unit()`, pick a target, `move_squad()`, `release_squad()`. |
| `09_attack_with_a_squad.brn` | Attack when there are enough units, and pick a new enemy when the target dies. |
| `10_squad_template.brn` | `[SquadTemplate]` and `SQUAD EACH_TEMPLATE`: the rules fill a squad for you. |
| `11_starport_order.brn` | `order_from_starport()`, fallback by priority, and `pause()`. |
| `12_arithmetic.brn` | Calculate with `+`, `-` and `*` in a comparison and after `SET`. |
| `13_alarm_variables.brn` | Alarm variables (`base_attacked`, `threat_cell`): react to them and clear one with `SET ... TO FALSE`. |
| `14_alarm_timer.brn` | `alarm_ticks_left()`: read the timer of an alarm and cut the alarm short. |
| `15_alarm_duration.brn` | The `[Alarms]` section: set how long each alarm stays on. |
| `16_what_can_i_build.brn` | `can_build_entity()` and `upgrade_available()`: what the player can build or upgrade now, apart from the credits. |
| `17_start_upgrade.brn` | `start_upgrade()`: start a unit upgrade and a structure upgrade, with and without `upgrade_available()`. |
| `18_special_weapons.brn` | `special_available()` and `special_ready()`: when the palace offers a special and when it waits for a target. |
| `19_army_size.brn` | `army_size()` and `idle_army_count()`: how many units can attack, and how many of them wait. |
| `20_game_time.brn` | `game_time()`: rules that change with the time the brain has been thinking. |
| `21_mission_level.brn` | `mission_level()`: rules that change with the campaign mission. |
| `22_launch_special.brn` | `launch_special()`: fire the death hand at an enemy or at a cell. |
| `23_upgrade_state.brn` | `upgrade_available()`, `is_upgrading()` and `upgrade_applied()`: follow an upgrade from offered to done. |
| `24_scout.brn` | `scout()`: the engine picks a unit and lets it explore the dark part of the map. |
| `25_reserve_money.brn` | `reserve_money()` and `reserved_money()`: save up for a palace while other rules leave those credits alone. |
| `26_defend_the_base.brn` | `repair_structure()`, `recall_damaged_units()` and `send_to_threat()`: mend what is damaged and answer attacks on the base and the harvesters. |
| `27_repair_rate.brn` | `set_repair_rate()`: repair units faster while the base is under attack. |
| `28_saboteur.brn` | `select_squad_target(ENEMY_STRUCTURE)`: walk the saboteur into an enemy structure. |
| `29_load_rules.brn` | `load_rules()`: load a package of rules while playing (`29_load_rules_package.brn`), and how a rule guards itself from loading again. |
| `30_once.brn` | `ONCE`: a rule that is removed after it did its action one time, also per `FOR` item. |

A test loads every file in the folder, so the examples always match the real rule language.
