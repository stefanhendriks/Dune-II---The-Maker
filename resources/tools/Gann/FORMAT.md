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

# Batch CSV files

`flappy_sim --batch <file>` writes `<file>.simulations.csv` and `<file>.networks.csv`. Both use a comma as separator and a decimal point, start with a header row and have one row per line of the batch file, in that order.

`simulations.csv` has the columns named in its header. `won_generation` is empty when the simulation never won.

`networks.csv` names only its first four columns: `line`, `topology` (the layer sizes, input first, as `3-4-1`), `hidden_activation` and `output_activation`. The rest of each row are the values of the best network in the order of the Gann2 format: per layer, per neuron, its bias, then one weight per neuron of the previous layer. They are written in scientific form with 9 significant digits, and rows of different topologies have different lengths.

For a failed simulation `best_fitness` and `won_generation` are empty, and its row in `networks.csv` holds the line number only.
