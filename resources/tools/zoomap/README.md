# zoomap

A developer scenario with every unit and structure side by side, for looking at sprites and trying behaviour.
It is not part of the release package.

## Start it

1. Package the game (`create_release`).
2. Copy `zoo.ini` over `bin/campaign/maps/scena001.ini`. Never commit this over the shipped mission.
3. Run the game, choose Campaign, House Atreides, and play the first mission.

Run `create_release` again to get the shipped mission back.

Shortcut, without copying: set `Debug=true` in `bin/settings.ini`, run the game from `bin/` in a checkout, choose
Campaign and click the small blue star left of the planet on the "Select your House" screen.

## Change it

`zoo.ini` is generated: edit `zoo_map.py` and run `python zoo_map.py`. The unit and structure types come from
`resources/units.ini.org` and `resources/structures.ini.org`. The script stops when a new type has no place.

- Structures, walls and concrete need rock (or concrete). On sand the game skips them without a message.
- Ground units stand on rock so the sandworm, which is out on the sand, leaves them alone.
- The harvester drives off to harvest and air units fly around, despite `Guard`.
- The layout fits seed 617. With another seed, check every cell again.
