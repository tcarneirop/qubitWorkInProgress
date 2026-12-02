# GRASP qubit mapping with custom SABRE and Qiskit

The GRASP implementation searches for initial mappings using the custom C++ SABRE evaluator. An optional Qiskit evaluation stage estimates the makespan of the best mapping produced by each GRASP iteration.

## Build

Use the patched Qiskit 2.6.2 Python wheel and activate the virtual environment prepared in `qiskit_c` (see its README). From this directory:

```bash
source ../../qiskit_c/.venv_test/bin/activate
make clean
make
```

The Python-backed build uses C++17, OpenMP, `-DQISKIT_PYTHON_EXTENSION`, the installed Qiskit C API headers, and `python3-config --includes` and `python3-config --embed --ldflags`. Do not link the separate standalone Qiskit C library into this executable. The virtual environment path should match the local installation.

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

| Option | Meaning |
| --- | --- |
| `-c`, `--circuit` | Input OpenQASM circuit |
| `-t`, `--topology` | Target topology, resolved through the IBM fake provider |
| `-i`, `--iteration` | Number of GRASP iterations |
| `-a`, `--alpha` | GRASP restricted candidate list parameter |
| `-w`, `--workers` | OpenMP workers for GRASP iterations |
| `--depth` | Minimize custom SABRE depth (default); gate count breaks ties |
| `--swaps` | Minimize custom SABRE gate count as the SWAP-related objective; depth breaks ties |
| `--grasp-seed` | GRASP base seed; random if omitted |
| `--sabre-seed` | Shared SABRE seed; random if omitted |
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

The Qiskit callbacks are currently sequential; MPI evaluation of independent candidates is planned, not implemented. When using multiple custom SABRE trials, the internal trial reduction selects by gate count; in depth mode this does not necessarily return the lowest-depth trial. Keep the two trial parameters separate when designing experiments.

## Current validation and next experiments

The user reported successful functional tests of the GRASP and 2-change/3-change drivers with and without the Qiskit pipeline and optimization. Similar results in these tests do not establish equivalence between objectives or optimization levels. Next, compare depth and gate-count objectives in terms of Qiskit makespan, investigate trial count versus quality and cost, and then evaluate MPI parallelism.
