# SABRE Layout + Routing benchmark (Qiskit C API 2.6.2)

These files add a **new executable**, without changing `sabre_test.cpp`, `layout_utils.hpp`, or any earlier test:

- `benchmark_utils.hpp` — shared CLI parsing, per-run result structure, mean/sample standard deviation, CSV output.
- `sabre_benchmark.cpp` — SABRE-specific runner, circuit reconstruction, timing and metrics.

Place both files in `~/qubitWorkInProgress/qiskit_c/` beside your existing headers.

## Makefile

Add `sabre-bench` to `.PHONY` and append the following rule (the recipe line starts with a **tab**):

```make
sabre-bench:
	$(CXX) $(CXXFLAGS) $(INCLUDES) sabre_benchmark.cpp -o sabre_benchmark.exe $(LDFLAGS)
```

## Usage

```bash
make sabre-bench
./sabre_benchmark.exe ../NEW_Bechmark/test.qasm --runs 10 --seed 42 \
  --seed-step 1 --iterations 4 --swap-trials 20 --random-trials 20 \
  --csv sabre_test.csv
./sabre_benchmark.exe ../NEW_Bechmark/ising_model_16.qasm --runs 20 --seed 42 --csv ising_sabre.csv
```

All options have defaults except the QASM filename. If `--seed` is omitted, a random base seed is generated. `--seed-step 1` uses seeds 42, 43, 44, ...; `--seed-step 0` repeats the same seed across runs. The latter is useful for timing variation; it does not independently explore distinct SABRE random starts. Fixed seeds improve reproducibility but do not guarantee bitwise-identical timing or outcomes across different software/hardware environments.

## Metrics and experimental constraints

- `seconds`: wall-clock duration of the standalone SABRE Layout + Routing call only. Parsing, circuit creation, target creation, counts and CSV writing are excluded.
- `swaps`: number of `swap` operations in the resulting circuit, **before** any subsequent decomposition of SWAPs into basis gates.
- `instructions`, `gates`, `depth`: measured on the post-SABRE physical circuit, using the project’s existing `circuit_metrics.hpp` helpers.
- Best-run summaries are described below.
- `sample_stddev`: sample standard deviation (denominator `N-1`); zero for a single run.
- A clean `QkCircuit` is reconstructed from `ParsedCircuit` before **every** invocation: the standalone pass modifies its input in place.
- Same Albatroz target and SABRE parameters for all runs. No `optimization_level = 3`, gate optimization or scheduling is performed.
- The benchmark currently assumes circuits supported by `qasm_parser.hpp` and `qiskit_circuit.hpp` and at most 16 logical qubits.
- A CSV includes one row per run: `run,seed,seconds,pipeline_seconds,instructions,gates,swaps,depth,makespan_seconds`.
- For comparative experiments also record Qiskit version, CPU, Rayon thread count (`RAYON_NUM_THREADS`), compiler/build flags and machine load; do not draw conclusions from one run.

## Reusing for other algorithms

Keep `benchmark_utils.hpp`. Replace only the function invoked in the timed region and the algorithm-specific metrics in `sabre_benchmark.cpp`. The shared CLI/result data types can be extended with additional options and metrics as required.

## Validation

The code was prepared against the public Qiskit C API signatures and the existing project interfaces discussed in this conversation, but **could not be compiled in this environment** because the user's local Qiskit 2.6.2 headers/library and helper headers were not available here. Compile and test with `make sabre-bench` locally before relying on results.

## Dynamic-target benchmark and full pipeline

The preceding sections describe the original standalone executable. The separate Python-backed executable uses the locally patched Qiskit wheel (see README and patch documentation):

```bash
make sabre-bench-topology
./sabre_bench_topology.exe ../NEW_Bechmark/sym9_146.qasm --topology washington --runs 3 --seed 42 --pipeline --optimization-level 1 --scheduling asap --csv washington.csv
```

Without `--pipeline`, only SABRE Layout + Routing runs. With it, `pipeline_utils.hpp` performs Translation, Optimization and Scheduling via the shared `scheduling_utils.hpp`. `--scheduling` accepts `asap` (default) or `alap`. The full pipeline rejects Albatroz because it requires a Python target. Other topology names are resolved dynamically through `FakeProviderForBackendV2`. The routing SWAP count is collected before translation; gates, instructions and depth are measured on the optimized circuit before scheduling delays. `seconds` measures Layout + Routing; `pipeline_seconds` measures from the same start through Scheduling and makespan estimation, including intermediate work. `makespan_seconds` estimates the target circuit duration, not actual device runtime. Zero pipeline/makespan values indicate those stages were not requested. CSV/terminal rows in the latest validated version use `run,seed,seconds,pipeline_seconds,instructions,gates,swaps,depth,makespan_seconds`. The summary reports three best-run criteria as described below.

Washington (127 qubits) and Montreal (27 qubits) completed full-pipeline tests. Washington seed 42 at level 1 returned 587 gates, depth 364, 79 routing SWAPs and estimated makespan 0.00012519111111111136 s in the reported ASAP run. Cairo failed during Translation in one full-pipeline test; the cause remains unknown. The pipeline was extracted to `pipeline_utils.hpp` and the user reported successful validation. These tests are not a controlled hardware or scheduling comparison. The heuristics use a separate mapping/routing flow and reuse only the Scheduling helper.

## Current CLI and reporting

| Option | Default | Meaning |
| --- | --- | --- |
| `--runs` | 10 | Independent benchmark runs |
| `--seed` | random | Base seed |
| `--seed-step` | 1 | Increment between run seeds; 0 repeats the seed |
| `--iterations` | 4 | SABRE forward/backward refinement iterations |
| `--swap-trials` | 20 | SABRE routing trials |
| `--random-trials` | 20 | Random layout trials |
| `--topology` | albatroz | Target name (dynamic benchmark) |
| `--pipeline` | off | Translation, Optimization and Scheduling (dynamic benchmark) |
| `--optimization-level` | 0 | Later-stage optimization level, 0–3 |
| `--scheduling` | asap | asap or alap |
| `--csv` | unset | Optional per-run CSV output |

```bash
./sabre_bench_topology.exe ../NEW_Bechmark/sym9_146.qasm \
    --runs 10 --iterations 10 --swap-trials 20 --random-trials 20 \
    --topology melbourne --optimization-level 3 --pipeline --seed 42
```

The summary reports the mean and sample standard deviation for SABRE time, pipeline time (when enabled), gate count, depth and makespan (when available). SWAP count is retained in individual run records and the CSV, but is no longer displayed in the two summary tables. The best-solutions table contains:

- **Best by depth:** lowest depth, then gate count, then SABRE time.
- **Best by gates:** lowest gate count, then depth, then SABRE time.
- **Best by makespan:** lowest positive estimated makespan, when available.

Every column describes one complete run. Each column reports all metrics of the run selected by its named criterion, not separate minima for every metric. Gate count after translation/optimization is not necessarily a fixed function of pre-translation SWAP count. The CSV schema is unchanged.

### Parser correction (December 2, 2026)

The previous `parse_benchmark_args()` revision silently ignored `--iterations`, `--swap-trials`, `--random-trials` and `--seed-step`. The correction adds all four branches and rejects unknown options. The driver already forwards the three SABRE parameters to `run_sabre_layout()` and computes each seed as `seed + i * seed_step`. Older measurements that attempted to override those defaults must be treated accordingly. Verify the corrected build with:

```bash
./sabre_bench_topology.exe ../NEW_Bechmark/sym9_146.qasm \
    --runs 2 --iterations 7 --swap-trials 13 --random-trials 17 \
    --seed 42 --seed-step 3 --topology melbourne
```

Expected configuration: `iterations=7 swap_trials=13 random_trials=17`, seeds 42 and 45. This is a proposed regression check, not a recorded successful run. The current `layout_utils.hpp` was subsequently inspected and confirmed to assign all four SABRE options (`seed`, `max_iterations`, `num_swap_trials`, `num_random_trials`) before invoking the C API. The specific two-run regression command above was not reported executed.

### Reported parser validation (December 2, 2026)

```bash
./sabre_bench_topology.exe ../NEW_Bechmark/square_root_7.qasm \
    --runs 10 --topology boeblingen --optimization-level 2 --pipeline \
    --swap-trials 1 --iterations 10 --random-trials 10
```

The execution printed:

```text
Runs: 10
SABRE: iterations=10 swap_trials=1 random_trials=10
Pipeline? 1
Optimization level: 2
Scheduling: asap
Topology: boeblingen
```

The current C++ call chain and the printed non-default configuration were checked. Explicit `--seed 1` and omitted `--seed` were also checked; the latter generated a random base seed. A separate non-default `--seed-step` runtime regression remains to be recorded. The current parser computes the per-run seed as `opt.seed + i * opt.seed_step` and checks for overflow.

The benchmark summary formatting was revised subsequently to show `Best by depth`, `Best by gates`, and (if scheduled) `Best by makespan`. The final gates-only formatting revision was supplied as code; a separate compilation/run of that exact final revision was not reported here. The standalone benchmark is not the MPI GRASP driver.
