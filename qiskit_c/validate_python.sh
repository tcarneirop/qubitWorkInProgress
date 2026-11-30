#!/bin/bash

python - <<'PY'
from qiskit import QuantumCircuit, transpile
from qiskit_ibm_runtime.fake_provider import FakeProviderForBackendV2

provider = FakeProviderForBackendV2()
backend = provider.backend("fake_washington")

circuit = QuantumCircuit(3)
circuit.h(0)
circuit.cx(0, 2)

for method in ["asap", "alap"]:

    result = transpile(
        circuit,
        backend=backend,
        initial_layout=[0, 1, 2],
        optimization_level=0,
        routing_method="sabre",
        seed_transpiler=42,
        scheduling_method=method
    )

    print(f"\nScheduling: {method}")
    print("Operations:", result.count_ops())
    print("Depth:", result.depth())
    print("Makespan (s):", result.estimate_duration(backend.target, "s"))
PY
