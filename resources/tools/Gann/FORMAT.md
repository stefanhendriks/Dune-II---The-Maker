# Gann2 save format

A saved network is a text file with three lines:

```
Gann2 3 3 4 1
tanh, sigmoid
<weights>
```

1. `Gann2`, the number of layers, then the size of each layer (input first).
2. The activation of the hidden layers, then of the output layer: `sigmoid`, `sigmoid_cached`, `linear`, `threshold`, `tanh` or `relu`.
3. All weights, separated by spaces. Per neuron: the bias weight, then one weight per neuron of the previous layer.

The older one line format is not supported: loading it fails with an error.

# Batch input

`flappy_sim --batch <file>` reads a CSV file, whatever its name. It uses a comma as separator and a decimal point, without quoted cells. A line starting with `#` is skipped wherever it is, so title lines may come first: it is not simulated, not counted and not in the output. The first other line is a header that names the seven genetics parameters and `seed` once each, in any order: `mutation_rate`, `mutation_strength`, `mutation_method`, `crossover_rate`, `crossover_method`, `tournament_size`, `elite_count` and `seed`. Every following line holds one value for each of them. There are no defaults, and empty lines are errors. A UTF-8 byte order mark and Windows line ends are accepted. `mutation_rate` and `crossover_rate` are from 0 to 1, `mutation_strength` is 0 or more, `mutation_method` is `gaussian` or `reset`, `crossover_method` is `uniform` or `blend`, `tournament_size` is a whole number above 0, `elite_count` a whole number and `seed` a whole number from 0 that fits in 64 bits. Error messages count the lines of the file, skipped lines included. In the output, `line` is the number of the data row, not counting skipped lines, so the first simulated row is 1.

The output names are the input name followed by `.results.txt`, `.simulations.csv` and `.networks.csv`: `runs.csv` gives `runs.csv.results.txt`, `runs.csv.simulations.csv` and `runs.csv.networks.csv`.

# Batch CSV files

`flappy_sim --batch <file>` writes `<file>.simulations.csv` and `<file>.networks.csv`. Both use a comma as separator and a decimal point, start with a header row and have one row per simulated data row of the batch file, in that order.

`simulations.csv` has the columns named in its header. `won_generation` is empty when the simulation never won.

`networks.csv` names only its first four columns: `line`, `topology` (the layer sizes, input first, as `3-4-1`), `hidden_activation` and `output_activation`. The rest of each row are the values of the best network in the order of the Gann2 format: per layer, per neuron, its bias, then one weight per neuron of the previous layer. They are written in scientific form with 9 significant digits, and rows of different topologies have different lengths.

For a failed simulation `best_fitness` and `won_generation` are empty, and its row in `networks.csv` holds the line number only.

# Validation CSV file

`flappy_validate <network file> <number of worlds>` appends one row per run to `<network file>.validation.csv`, in the same CSV style, with the header `topology,seed,passed,total`. The header is written when the file is new. `topology` is as in `networks.csv`, `passed` and `total` are those of the console line, and `seed` is the random seed of the `std::mt19937_64` generator that drew the seeds of the worlds of that run.
