#!/bin/bash

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR" || exit 1

export QISKIT_VENV="${QISKIT_VENV:-$SCRIPT_DIR/.venv_test}"

echo "=== 1. Qiskit setup and sanity checks ==="
bash setup_qiskit.sh || exit 1

source "$QISKIT_VENV/bin/activate" || exit 1

echo "=== 2. Python validation ==="
bash validate_python.sh || exit 1

echo "=== 3. Building C++ executables ==="
make -B sabre-bench-topology || exit 1
make -B heuristics-topology || exit 1

QASM="../NEW_Bechmark/sym9_146.qasm"

echo "=== 4. SABRE full pipeline ==="
./sabre_bench_topology.exe "$QASM" \
    --topology melbourne --runs 1 --seed 42 \
    --pipeline --optimization-level 0 \
    --scheduling alap || exit 1

for heuristic in 2 3; do

    echo "=== ${heuristic}-change: Routing only ==="

    ./heuristics_topology.exe "$QASM" \
        "$heuristic" 5 0 0 0 0 melbourne asap 0 128 42 \
        || exit 1

    echo "=== ${heuristic}-change: Full pipeline ==="

    ./heuristics_topology.exe "$QASM" \
        "$heuristic" 5 0 1 1 1 melbourne asap 0 128 42 \
        || exit 1

done

echo
echo "=== ALL VALIDATION TESTS PASSED ==="
echo "To activate the validated Python environment, run:"
echo "source $(pwd)/.venv_test/bin/activate"
echo "=== ALL VALIDATION TESTS PASSED ==="