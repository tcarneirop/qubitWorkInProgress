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

The [GRASP driver](GRASP_to_translate/translation/README.md) combines custom SABRE construction/local search with optional Qiskit makespan evaluation. The standalone Qiskit SABRE benchmark reports best runs by depth, gate count and makespan (when available). Routing SWAP counts remain in the individual run records and CSV. See the [benchmark documentation](qiskit_c/SABRE_BENCHMARK.md).

### Hybrid MPI + OpenMP + Qiskit execution

The GRASP driver supports multiple MPI processes on a single machine. Each rank independently runs its GRASP iterations with OpenMP, then evaluates the selected mapping of each iteration through its own Python-backed Qiskit context when `--schedule` is enabled. Rayon controls the internal Qiskit thread pool. Only the main thread performs MPI communication (`MPI_THREAD_FUNNELED`).

From `GRASP_to_translate/translation`, with the patched Qiskit virtual environment active and MPI installed, build using the GRASP Makefile (`mpicxx`):

```bash
source ../../qiskit_c/.venv_test/bin/activate
make clean
make
```

Example (reported single-machine execution):

```bash
RAYON_NUM_THREADS=8 mpirun -np 2 --bind-to none ./grasp_exe \
    -c ../../NEW_Bechmark/sym9_146.qasm \
    -i 1000 -t boeblingen -a 0.6 -w 8 \
    --optimization-level 2 --num-trials 20 --custom-num-trials 1 \
    --schedule --scheduling asap
```

`-i` currently specifies iterations **per MPI rank**: this command executes 2,000 iterations in total. `-w` specifies requested OpenMP workers per rank, while `RAYON_NUM_THREADS` controls the Qiskit pool per process. `--num-trials` controls Qiskit SABRE Routing trials and `--custom-num-trials` controls custom SABRE trials. The GRASP driver uses `--schedule` to enable the complete Qiskit evaluation, not the standalone benchmark's `--pipeline` flag. The default GRASP objective is depth; `--swaps` selects gate count in the custom implementation. When scheduling is enabled, the final winner is selected by estimated makespan regardless of the construction/local-search objective.

Each rank reports its local solution and elapsed time. Rank 0 reports the global winner, its mapping and metrics, and the maximum local execution time. The selection uses `MPI_MINLOC` (with a second reduction for the structural tie-breaker when scheduling is disabled) and broadcasts the winning mapping and metrics. The measured region starts after an MPI barrier and ends after the local GRASP and its Qiskit callbacks, before the final solution reduction and report. Thus the reported global time is not the complete `mpirun` wall time.

The tested Open MPI 4.1.6 default binding restricted each rank to one physical core (two logical CPUs) with two ranks. `--bind-to none` allowed both ranks to access all 16 logical CPUs. This is a useful exploratory configuration, not exclusive core allocation. Control CPU affinity and thread counts explicitly for formal performance experiments.

### Preliminary single-machine performance

For the command above and its one-rank counterpart, with 1,000 iterations, eight OpenMP workers and eight Rayon threads per rank:

| MPI ranks | Total iterations | Maximum local time (s) | Aggregate iterations/s |
| ---: | ---: | ---: | ---: |
| 1 | 1,000 | 23.5391 | 42.48 |
| 2 | 2,000 | 26.9324 | 74.26 |

The observed time ratio is 87.4% (`T1/T2`), and aggregate throughput increases by about 1.75x. These are exploratory weak-scaling-style measurements on the same machine, not a controlled weak-scaling study with proportionally increasing physical resources. Independent seeds, resource contention, and affinity must be controlled before drawing formal scaling conclusions.

### Current priorities

- Synchronize GRASP and SABRE base seeds across ranks and assign distinct, reproducible global iteration IDs. Fixed seeds have reproduced the same solution in separate ranks, but unique iteration streams across ranks remain to be implemented/verified.
- Retain `-i` as iterations per rank for now; automatic global iteration distribution is deferred.
- Add alternative local-search strategies and alternative custom SABRE implementations after the MPI foundation is complete.
- Validate multi-node execution, environment deployment, CPU placement and controlled performance experiments. Multi-node execution has not yet been validated.
