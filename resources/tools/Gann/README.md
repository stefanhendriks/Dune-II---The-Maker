# Flappy and Gann example

This standalone example trains 200 birds to fly through pipes. Each bird has a
`Gann` network (3 inputs, one hidden layer of 4 neurons, 1 output). The inputs
are the offset to the centre of the opening, the distance to the next pipe and
the vertical speed. An output above 0.5 makes the bird jump. Fitness is the
survival time plus 500 for every pipe passed.

The simulation settings and physics are in `World.hpp` and `World.cpp`.

Both programs build a `GannPopulationConfig` for `FlappyTraining`: population
size, topology, activation functions and genetic settings. You can change the
number and size of the hidden layers, but the network needs exactly 3 inputs
and 1 output.

`GannPopulation` evaluates every bird, then uses `GannGenetics` for tournament
selection, crossover, mutation and elitism. Every round uses the same course
(seed 42) and ends when all birds are dead. Training stops as soon as one bird
passes the target number of pipes within one round; there is no limit on time
or generations. Fitness drives evolution, it does not decide when to stop.
After the stop the population and the winning bird stay available; the fitness
of the other birds is their state at that moment. Success on this course does
not mean the networks also handle other courses.

From this folder, with a C++23 compiler:

```sh
make
./build/flappy_sim
```

`flappy_sim` runs without a window and does not need SDL3. `make` builds it and
the Gann library; when SDL3 is found it also builds `flappy_demo`. To build the
graphical version yourself, install SDL3 and run:

```sh
make demo
./build/flappy_demo
```

The library alone builds with `make build/libgann.a`.

The `flappy_demo` window shows the living birds, the pipes, the generation and
the speed. Space pauses, the up and down arrows double or halve the speed and
Escape closes the window. The statistics per generation are printed in the
terminal. When the target is reached the terminal shows the winning bird, the
topology, the activation functions and the weights and biases of its network; a
bias belongs to an input with value -1. The starting speed is about 60 steps
per second.

Both programs use the same target, 500 pipes by default. To set it to 20:

```sh
./build/flappy_demo --pipes 20
./build/flappy_sim --pipes 20
```

After every win the champion network is saved in the Gann2 format (see
`FORMAT.md`) in the `saved_networks` folder of the current directory, as
`run_YYYY-MM-DD_HH-MM-SS-mmm.gann` (local time). `--save-best path` also writes
a copy to that path, overwriting an existing file.

`./build/flappy_sim --batch runs.csv` runs one simulation per data row of a CSV
file of genetics parameters and seeds, in parallel; lines starting with `#` are
skipped, also title lines before the header. See `FORMAT.md` for the input and the
result files.

`./build/flappy_validate network.gann 100` tests a saved network in 100 new
worlds, prints `passed / total` and appends one row per world to
`network.gann.validation.csv` (see `FORMAT.md`).

The tests need Catch2 v3, not SDL3:

```sh
make test
```
