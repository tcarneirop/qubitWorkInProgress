# Qubit Mapper

Qubit mapping and routing experiments for OpenQASM circuits, with optimization of either the circuit's gate count or its depth.

## Building

```bash
make clean
make all
```

Both executables are built from the same source code. Compile-time definitions select the optimization objective:

- `gates_qubit.exe` — gate count optimization.
- `depth_qubit.exe` — circuit depth optimization.

Both executables share the same CLI11 command-line interface.

## Running

The required inputs are a hardware topology and a QASM circuit.

```bash
./depth_qubit.exe --topology albatroz --qasmfile NEW_Bechmark/sym9_193.qasm
```

To display the available command-line options:

```bash
./depth_qubit.exe --help
```

### Command-line options

| Option | Description |
| --- | --- |
| `--topology <name>` | **Required.** Hardware topology: `albatroz` (16 qubits), `boeblingen` (20), `cairo` (27), or `melbourne` (15). |
| `--qasmfile <path>` | **Required.** Input QASM circuit. |
| `--depth-percent <float>` | Fraction of the permutation used to generate a pool or fix the Jurema search. |
| `--pool-percent <float>` | Fraction of the pool used by DFS or of the solution pool to explore. |
| `--sabre-runs <int>` | Number of SABRE runs (default: 20). |
| `--num-rand-sols <int>` | Number of random solutions evaluated to obtain an initial upper bound (default: 100). |
| `--num-rand-sols-chosen <int>` | Number of random solutions selected for further exploration (default: 100). |
| `--sols-skip <uint>` | Number of complete non-improving solutions before stopping. A value of `0` disables this condition (default: 0). |
| `--search <code>` | Search algorithm (see below). |
| `--pruning` | Enable SABRE routing with cost-bounded early termination. |
| `--recursive` | Enable recursive k-change search. |
| `--plot` | Enable plotting of random solutions. |
| `--permutation <ints...>` | Evaluate a given initial mapping. |
| `-h`, `--help` | Display command-line help. |

### Search algorithms

| Code | Algorithm |
| --- | --- |
| `d` | Depth-first search (DFS) |
| `j` | Jurema search |
| `2` | 2-change neighborhood search |
| `3` | 3-change neighborhood search |
| `t` | Tests |
| `a` | Random (aleatoire) search |

### 2-change and 3-change searches

The k-change heuristics explore alternative initial mappings by exchanging the physical qubit assignments of selected logical qubits.

#### 2-change search

```bash
./depth_qubit.exe \
    --qasmfile NEW_Bechmark/sym9_193.qasm \
    --topology albatroz \
    --search 2 \
    --num-rand-sols 1 \
    --num-rand-sols-chosen 1 \
    --sabre-runs 1
```

#### 3-change search with pruning

```bash
./depth_qubit.exe \
    --qasmfile NEW_Bechmark/sym9_193.qasm \
    --topology albatroz \
    --search 3 \
    --num-rand-sols 1 \
    --num-rand-sols-chosen 1 \
    --sabre-runs 1 \
    --pruning
```

### Recursive neighborhood search

The `--recursive` flag enables recursive k-change exploration. Whenever a candidate improves the incumbent solution, its neighborhood is explored recursively.

```bash
./depth_qubit.exe \
    --qasmfile NEW_Bechmark/sym9_193.qasm \
    --topology albatroz \
    --search 2 \
    --num-rand-sols 1 \
    --num-rand-sols-chosen 1 \
    --sabre-runs 1 \
    --recursive \
    --pruning
```

Recursive exploration and cost-bounded routing are controlled independently through `--recursive` and `--pruning`.

### Jurema search

```bash
./depth_qubit.exe \
    --topology albatroz \
    --qasmfile NEW_Bechmark/z4_268.qasm \
    --search j \
    --depth-percent 0.7 \
    --sabre-runs 20
```

Use the same CLI parameters with `gates_qubit.exe` to optimize gate count instead of circuit depth.

### Evaluating a given mapping

Supply the mapping elements directly through `--permutation` or use the auxiliary script:

```bash
./depth_qubit.exe \
    --topology albatroz \
    --qasmfile NEW_Bechmark/z4_268.qasm \
    --permutation $(./scripts/cleanPermutation.sh "[11, 3, 0, 1, 12, 4, 15, 13, 6, 5, 8]")
```

The application evaluates the routing cost of the given mapping on the selected hardware topology. The number of mapping elements must match the number of logical qubits in the input circuit.

## Qiskit C API implementation

A separate implementation based on the Qiskit 2.6.2 C API is available in the [`qiskit_c`](./qiskit_c) directory.

It includes SABRE benchmarks, configurable routing trials, recursive and non-recursive 2-change and 3-change heuristics, dynamic hardware topology loading, circuit translation, optimization, and scheduling.

Installation, validation, and usage are documented in [`qiskit_c/README.md`](./qiskit_c/README.md).

## GRASP integration

The [GRASP driver](GRASP_to_translate/translation/README.md) combines custom SABRE construction/local search with optional Qiskit makespan evaluation. The standalone Qiskit SABRE benchmark reports best runs by depth, SWAP count and makespan, including gate count for each selected run. See the [benchmark documentation](qiskit_c/SABRE_BENCHMARK.md).
