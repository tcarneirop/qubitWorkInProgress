# GRASP qubit mapping with custom SABRE and Qiskit

The GRASP implementation searches for initial mappings using the custom C++ SABRE evaluator. An optional Qiskit evaluation stage estimates the makespan of the best mapping produced by each GRASP iteration.

The current driver also supports MPI across independent GRASP iterations, with OpenMP and optional Qiskit/Rayon parallelism inside each rank.

## Build

Use the patched Qiskit 2.6.2 Python wheel and activate the virtual environment prepared in `qiskit_c` (see its README). From this directory:

```bash
source ../../qiskit_c/.venv_test/bin/activate
make clean
make
```

The Python-backed build uses `mpicxx`, C++17, OpenMP, MPI, `-DQISKIT_PYTHON_EXTENSION`, the installed Qiskit C API headers, and `python3-config --includes` and `python3-config --embed --ldflags`. Do not link the separate standalone Qiskit C library into this executable. The virtual environment path should match the local installation. The tested single-node environment used Open MPI 4.1.6 and GCC 13.3.0. Check `mpicxx --version` and `mpirun --version` before building. The driver initializes MPI with `MPI_Init_thread` requesting `MPI_THREAD_FUNNELED`; only the initializing thread performs MPI calls.

## Usage

```bash
./grasp_exe -c ../../NEW_Bechmark/sym9_146.qasm \
    -i 10 -t washington -a 0.5 -w 8 \
    --grasp-seed 128 --sabre-seed 42 --depth \
    --custom-num-trials 1
```

Full pipeline:

```bash
./grasp_exe -c ../../NEW_Bechmark/sym9_146.qasm \
    -i 10 -t washington -a 0.5 -w 8 \
    --grasp-seed 128 --sabre-seed 42 --swaps \
    --custom-num-trials 1 --schedule --num-trials 50 \
    --optimization-level 2 --scheduling asap
```

### MPI execution (single node)

The following command was used in the exploratory two-rank experiment:

```bash
RAYON_NUM_THREADS=8 mpirun -np 2 --bind-to none ./grasp_exe \
    -c ../../NEW_Bechmark/sym9_146.qasm \
    -i 1000 -t boeblingen -a 0.6 -w 8 \
    --optimization-level 2 --num-trials 20 --custom-num-trials 1 \
    --schedule --scheduling asap
```

Currently `-i` and `-w` are **per rank**. This command requests 2,000 iterations in total, with eight OpenMP workers and a Rayon pool of eight threads per rank. Automatic distribution of a global iteration budget is not implemented. Run from this directory with the patched Python environment active.

| Option | Meaning |
| --- | --- |
| `-c`, `--circuit` | Input OpenQASM circuit |
| `-t`, `--topology` | Target topology, resolved through the IBM fake provider |
| `-i`, `--iteration` | Number of GRASP iterations per MPI rank |
| `-a`, `--alpha` | GRASP restricted candidate list parameter |
| `-w`, `--workers` | OpenMP workers for GRASP iterations per rank |
| `--depth` | Minimize custom SABRE depth (default); gate count breaks ties |
| `--swaps` | Minimize custom SABRE gate count as the SWAP-related objective; depth breaks ties |
| `--grasp-seed` | GRASP base seed; random if omitted |
| `--sabre-seed` | SABRE seed shared by the custom and Qiskit routers within a rank; random if omitted |
| `--custom-num-trials` | Custom SABRE trials per evaluation (default 1) |
| `--num-trials` | Qiskit fixed-mapping SABRE trials (default 5) |
| `--schedule` | Enable full Qiskit evaluation of each iteration winner |
| `--optimization-level` | Qiskit optimization level 0–3 (default 0); fixed-mapping routing remains level 0 |
| `--scheduling` | asap (default) or alap |

## Objectives and evaluation flow

1. Load a Python-owned Qiskit target and construct a shortest-path distance matrix from its connectivity using BFS.
2. Perform GRASP construction and local search with the custom SABRE evaluator. The objective controls construction, local search and incumbent selection.
3. Return the best custom mapping, depth and gate count. The custom evaluator does not currently return an independent SWAP count; `--swaps` uses gate count rather than an explicitly counted number of SWAPs.
4. If `--schedule` is enabled, retain the winner of each GRASP iteration and evaluate these mappings through Qiskit after the OpenMP region. Complete each logical mapping with unused physical qubit indices before generating the Qiskit layout. Run fixed-mapping Routing, Translation, Optimization and Scheduling. Select the overall Qiskit winner by estimated makespan.

The best custom GRASP mapping and the best Qiskit makespan mapping need not be identical. Qiskit reports pre-translation SWAPs, structural metrics before scheduling delays, and estimated makespan. These gate and depth metrics are not necessarily directly comparable with the custom router's structural counts. Without `--schedule`, no Qiskit routing evaluation is performed.

## Parallel execution and reproducibility

GRASP iterations use OpenMP; the per-iteration RNG is initialized with `grasp_seed + task_id`. The two SABRE implementations receive the same base SABRE seed. For portable seed handling across both implementations, use a nonnegative seed representable as a 32-bit unsigned integer. Each custom routing call uses one worker to avoid nested parallelism. Qiskit may use internal Rayon parallelism; control it with `RAYON_NUM_THREADS`.

The user reported identical results with fixed GRASP and SABRE seeds while varying the GRASP worker count. This is an empirical observation for the tested cases, not a guarantee of identical tie selection for all inputs or environments. Exact equal-cost incumbent ties may depend on arrival order. Timings are not expected to be identical.

The Qiskit callbacks are sequential within each rank, but different ranks execute their own GRASP iterations and Qiskit evaluations concurrently. Each rank initializes its own Python interpreter and Qiskit target; native pointers are not exchanged between ranks. When using multiple custom SABRE trials, the internal trial reduction selects by gate count; in depth mode this does not necessarily return the lowest-depth trial. Keep the two trial parameters separate when designing experiments.

## MPI reductions and reporting

`grasp_options.hpp` contains CLI parsing and configuration. `grasp_report.hpp` contains local and global reporting, including `grasp_mpi_get_results_and_print()`. `grasp_exe.cpp` retains orchestration and MPI initialization/finalization.

Each rank reports its local winner and local execution time. All ranks participate in the selection collectives; rank 0 additionally prints the global winner and global execution time.

| Mode | Primary selection | Secondary selection |
| --- | --- | --- |
| `--schedule` | Minimum estimated makespan | Rank on exact ties |
| `--depth` without scheduling | Minimum depth | Gate count, then rank |
| `--swaps` without scheduling | Minimum gate count | Depth, then rank |

`MPI_Allreduce` with `MPI_MINLOC` identifies the winner; without scheduling a second reduction resolves the secondary criterion among ranks tied on the primary objective. `MPI_Bcast` retrieves the winning mapping, depth, gates, SWAP count and makespan from the winning rank. All metrics belong to the same solution. Without scheduling, makespan is zero and the reported zero SWAP count denotes an unavailable metric, not an actual count. The current reduction assumes every rank has a valid local solution.

A barrier precedes `MPI_Wtime()` immediately before GRASP execution. Local elapsed time includes the GRASP call and its optional Qiskit callbacks, but excludes initialization, target loading and circuit preparation. `MPI_Reduce` with `MPI_MAX` obtains the slowest rank's elapsed time on rank 0. The reported global time currently excludes the final solution reduction, broadcasts and reporting; it is not end-to-end MPI runtime.

### MPI seeds and reproducibility: remaining work

Identical GRASP and SABRE seeds produced identical local winners in a reported two-rank test. Because the GRASP RNG uses a local iteration identifier, simply reusing the same base seeds across ranks repeats the search. Random seeds generated separately on each rank do not guarantee disjoint sequences either.

The planned solution is to broadcast common base seeds and use a unique global iteration identifier (for equal per-rank iteration counts, `rank * iterations + task_id`) for the GRASP RNG. This is not yet documented as implemented. With fixed total work and a common base seed, this design preserves the set of iteration seeds across rank counts; exact ties still require a consistent global tie-breaking rule. Keep the SABRE base seed common across ranks for controlled comparisons. Do not interpret current runs as validated rank-count-independent reproducibility.

### CPU affinity

The default Open MPI binding was observed to restrict each of two ranks to a single physical core (two hardware threads). This caused the GRASP worker count to be reduced to two. The following diagnostic checks the actual CPU masks:

```bash
mpirun -np 2 --report-bindings \
    bash -c 'echo "Rank $OMPI_COMM_WORLD_RANK"; taskset -pc $$; nproc'
mpirun -np 2 --bind-to none --report-bindings \
    bash -c 'echo "Rank $OMPI_COMM_WORLD_RANK"; taskset -pc $$; nproc'
```

With `--bind-to none`, both ranks could access CPUs 0–15 on the tested machine. This removes the observed restriction but does not partition cores exclusively between ranks. Record binding, OpenMP workers, Rayon pool sizes, SMT, and available CPUs in performance experiments. Explicit CPU partitioning and profiling remain future work.

### Exploratory single-node performance

The following reported runs used `sym9_146.qasm`, Boeblingen, alpha 0.6, optimization level 2, 20 Qiskit trials, one custom trial, ASAP scheduling and `--bind-to none`:

| MPI ranks | Iterations/rank | Total iterations | OpenMP/rank | Rayon/rank | Maximum local time (s) | Iterations/s |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 1,000 | 1,000 | 8 | 8 | 23.5391 | 42.48 |
| 2 | 1,000 | 2,000 | 8 | 8 | 26.9324 | 74.26 |

The observed time ratio `T1/T2` is approximately 87.4%, with an aggregate throughput gain of approximately 1.75x. These are exploratory weak-scaling-style measurements on one machine with eight physical cores and 16 logical CPUs, not a conventional weak-scaling study with proportional physical resources. Seed sequences, exclusive CPU allocation and repeated measurements have not been controlled. Throughput counts executed iterations, not necessarily distinct mappings. The cause of the timing differences has not been established.

## Current validation and next experiments

Successful functional tests were reported for GRASP and 2-change/3-change with and without the Qiskit pipeline and optimization. The CLI/reporting refactoring was compiled and tested with fixed seeds, producing the same reported solution. MPI initialization, local evaluation, global reductions and reporting were compiled and exercised on one machine. Similar results do not establish equivalence between objectives or optimization levels.

Remaining work:

- Synchronize base seeds and assign disjoint global iteration identifiers; validate reproducibility across MPI rank counts.
- Compare depth and gate-count objectives in terms of estimated Qiskit makespan; investigate trial counts versus quality and cost.
- Conduct controlled scaling and profiling experiments with explicit CPU affinity.
- Introduce additional local search strategies and alternative custom SABRE implementations.
- Optionally distribute a global iteration budget automatically (lower priority; `-i` currently remains per rank).
- Validate multi-node execution, including the patched Python environment and dependencies on every node. A shared filesystem may allow one installation to be reused, but this has not been validated; the required per-node checks and `validate_all.sh` workflow remain to be established.
