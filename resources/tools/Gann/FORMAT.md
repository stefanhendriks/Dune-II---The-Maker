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
