
#include <iostream>
#include <vector>
#include <numeric>
#include <algorithm>

#include <chrono>
#include <cstdint>
#include <limits>
#include <cstring>
#include <exception>

#include <Python.h>
#include <qiskit.h>
#include <memory>
#include <string>
#include <iomanip>

#include "../../qiskit_c/qasm_parser.hpp"
#include "../../qiskit_c/qiskit_circuit.hpp"
#include "../../qiskit_c/albatroz_target.hpp"
#include "../../qiskit_c/routing_utils.hpp"
#include "../../qiskit_c/circuit_metrics.hpp"
#include "../../qiskit_c/mapping_utils.hpp"
#include "../../qiskit_c/two_opt.hpp"
#include "../../qiskit_c/three_opt.hpp"
#include "../../qiskit_c/topology_utils.hpp"
#include "../../qiskit_c/scheduling_utils.hpp"
#include "surrogate_parameters.hpp"
#include "random_topology.hpp"

//$ ./heuristics_topology.exe ../NEW_Bechmark/sym9_146.qasm 3 1 2 1 1 1 boeblingen asap 1
//last one -- recursivity 

//./heuristics_topology.exe ../NEW_Bechmark/sym9_146.qasm 3 1 2 1 1 1 boeblingen asap 1 128 42, 128 é a mapping seed, 42  SABRE seed.

struct PythonGuard {
    ~PythonGuard() { Py_Finalize(); }
};

struct TargetDeleter {
    PyObject* owner = nullptr;

    void operator()(QkTarget* target) const {
        if (owner)
            Py_DECREF(owner);
        else
            qk_target_free(target);
    }
};

using TargetPtr = std::unique_ptr<QkTarget, TargetDeleter>;


int main(int argc, char* argv[]) {

    Py_Initialize();
    PythonGuard python_guard;

    if (qk_import() != 0) {
        PyErr_Print();
        return 1;
    }

    //getting the parameters from the command line
    const HeuristicParameters params = parameters_reading(argc, argv);
    print_parmeters(params);

    try {
        /*
         * Step 1: Read the input quantum circuit.
         */
        ParsedCircuit parsed = parse_qasm(params.qasmfile);

        /* Load the hardware target before checking the circuit size. */
        TargetPtr target_owner(nullptr, TargetDeleter{});

       
        PythonTarget loaded = load_python_target(params.topology);
        target_owner = TargetPtr(loaded.target, TargetDeleter{loaded.owner});
        

        QkTarget* target = target_owner.get();
        if (target == nullptr) {
            std::cerr << "ERROR: Could not create target\n";
            return 1;
        }

        PyObject* py_target = target_owner.get_deleter().owner;

        if (params.schedule) {
            if (!py_target) {
                std::cerr << "ERROR: Scheduling requires a Python target\n";
                return 1;
            }

            init_scheduling();
        }


        const uint32_t num_physical = qk_target_num_qubits(target);
        const uint32_t num_logical = static_cast<uint32_t>(parsed.n);

        if (parsed.n <= 0 || num_logical > num_physical) {
            std::cerr << "ERROR: Invalid number of logical qubits\n";
            return 1;
        }

        QkCircuit* circuit = create_qiskit_circuit(parsed);
        QkDag* logical_dag = qk_circuit_to_dag(circuit);

        if (logical_dag == nullptr) {
            qk_circuit_free(circuit);
            return 1;
        }

        /*
         * Step 3: Generate a random initial mapping.
         *
         * The mapping is a permutation of all
         * physical qubits, including unused physical qubits.
         */

    
        std::mt19937 rng(params.seed);

        // Generate a pool of unique random mappings.
        auto random_mappings = generate_random_mappings(
            num_physical,
            num_logical,
            params.num_rand_sols,
            rng
        );

        std::cout << "Generated random mappings: "
                << random_mappings.size() << '\n';

     


        /*
        * Step 4: Evaluate and rank the random mappings.
        */
        auto total_start = std::chrono::steady_clock::now();

        auto random_solutions = evaluate_random_mappings(
            logical_dag,
            target,
            random_mappings,
            num_logical,
            params,
            py_target
        );

        // Select the best random solution.
        std::vector<uint32_t> initial_mapping = random_solutions.front().mapping;

        MappingResult initial_result =
            random_solutions.front().result;

        std::cout << "Evaluated random mappings: "
                << random_solutions.size() << '\n';
        /*
         * Step 5: Generate the complete 2-opt neighborhood.
         *
         * Each neighbor exchanges two positions of the
         * original mapping.
         *
         * The current search exchanges logical positions only.
         */
      
        std::vector<uint32_t> best_mapping = initial_mapping;
        MappingResult best_result = initial_result;


        size_t evaluations = 0;

        // Accumulate routing time from all random solutions.
        double total_routing_time = 0.0;

        for (const auto& solution : random_solutions)
            total_routing_time += solution.result.time;
            

        // Multi-start local search.
        for (size_t i = 0; i < params.num_rand_sols_chosen; ++i) {

            const auto& solution = random_solutions[i];

            // Independent incumbent for each local search.
            auto local_best_mapping = solution.mapping;
            MappingResult local_best_result = solution.result;

            bool success = false;

            std::cout << "Multi-start search: "
                    << i + 1 << "/"
                    << params.num_rand_sols_chosen << '\n';

            if (params.heuristic == 2) {
                success = two_opt(
                    logical_dag, target, solution.mapping, num_logical,
                    local_best_mapping, local_best_result, evaluations,
                    total_routing_time, params.sabre_seed, params.num_trials,
                    params.optimization_level, params.translate, params.optimize,
                    params.schedule, py_target, params.scheduling.c_str(),
                    params.recursive, nullptr, params.minimize_swaps
                );
            }
            else if (params.heuristic == 3) {
                success = three_opt(
                    logical_dag, target, solution.mapping, num_logical,
                    local_best_mapping, local_best_result, evaluations,
                    total_routing_time, params.sabre_seed, params.num_trials,
                    params.optimization_level, params.translate, params.optimize,
                    params.schedule, py_target, params.scheduling.c_str(),
                    params.recursive, nullptr, params.minimize_swaps
                );
            }

            if (!success) {
                std::cerr << "ERROR: Heuristic execution failed\n";
                qk_dag_free(logical_dag);
                qk_circuit_free(circuit);
                return 1;
            }

            // Update the global incumbent.
            if (is_better(local_best_result, best_result,
                        params.schedule, params.minimize_swaps)) {

                best_mapping = local_best_mapping;
                best_result = local_best_result;
            }
        }


        auto total_end = std::chrono::steady_clock::now();

        double total_time =
        std::chrono::duration<double>(total_end - total_start).count();

        print_heuristic_results(initial_mapping, initial_result, best_mapping, best_result, params,
             evaluations,total_routing_time,total_time, num_logical);

        /*
         * Step 7: Release shared Qiskit objects.
         */
        qk_dag_free(logical_dag);
        qk_circuit_free(circuit);

    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
