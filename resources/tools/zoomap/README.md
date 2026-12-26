# zoomap

A developer scenario with every unit and structure side by side, for looking at sprites and trying behaviour.
`create_release` puts it in the package as `bin/campaign/maps/zoo.ini`.

## Start it

Set `Debug=true` in `bin/ini/settings.ini`, run the game, choose Campaign and click the small blue star left of the
planet on the "Select your House" screen.

After changing `zoo.ini`, package the game again (`create_release`).

## Change it

`zoo.ini` is generated: edit `zoo_map.py` and run `python zoo_map.py`. The unit and structure types come from
`resources/bin/ini/units.ini.org` and `resources/bin/ini/structures.ini.org`. The script stops when a new type has no place.

- Structures, walls and concrete need rock (or concrete). On sand the game skips them without a message.
- Ground units stand on rock so the sandworm, which is out on the sand, leaves them alone.
- The harvester drives off to harvest and air units fly around, despite `Guard`.
- The layout fits seed 617. With another seed, check every cell again.
