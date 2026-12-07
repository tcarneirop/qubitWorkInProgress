
#include <iostream>
#include <string>
#include <stdexcept>
#include <vector>
#include <queue>
#include <limits>
#include <numeric>
#include <chrono>
#include <random>
#include <Python.h>
#include <qiskit.h>
#include <cstring>
#include <iomanip>

#include "grasp.hpp"
#include "../../qiskit_c/qasm_parser.hpp"
#include "../../qiskit_c/topology_utils.hpp"
#include "../../qiskit_c/qiskit_circuit.hpp"
#include "../../qiskit_c/scheduling_utils.hpp"
#include "../../qiskit_c/circuit_metrics.hpp"
#include "../../qiskit_c/mapping_utils.hpp"
#include "../../qiskit_c/heuristic_parameters.hpp"


// RAYON_NUM_THREADS=8 mpirun -np 2  --bind-to none ./grasp_exe -c ../../NEW_Bechmark/sym9_146.qasm  -i 1000 -t boeblingen -a 0.6 -w 8 --optimization-level 2 --num-trials 20 --custom-num-trials 1 --schedule --scheduling asap
//RAYON_NUM_THREADS=8 ./grasp_exe -c ../../NEW_Bechmark/sym9_148.qasm  -i 50 -t boeblingen -a 0.6 -w 4 --optimization-level 2 --num-trials 20 --custom-num-trials 5 --schedule --scheduling asap --swap


MappingResult evaluate_grasp_iteration(
    int iteration,
    const std::vector<int>& mapping,
    const QkDag* logical_dag,
    const QkTarget* target,
    PyObject* py_target,
    uint32_t num_logical,
    const HeuristicParameters& params
) {
    const uint32_t num_physical = qk_target_num_qubits(target);

    // Complete the physical mapping
    std::vector<uint32_t> qiskit_mapping(
        mapping.begin(), mapping.end()
    );

    std::vector<bool> used(num_physical, false);

    for (uint32_t q : qiskit_mapping)
        used[q] = true;

    for (uint32_t q = 0; q < num_physical; ++q) {
        if (!used[q])
            qiskit_mapping.push_back(q);
    }

    // Evaluate the mapping using Qiskit
    MappingResult result;

    if (!evaluate_mapping(
            logical_dag, target, qiskit_mapping,
            num_logical, result,
            params.sabre_seed, params.num_trials,
            params.optimization_level,
            params.translate, params.optimize,
            params.schedule, py_target,
            params.scheduling.c_str()
        )) {
        throw std::runtime_error("Mapping evaluation failed");
    }

    #ifdef VERBOSE
    // Report iteration results
    std::cout << "\n=== GRASP Iteration " << iteration + 1
              << " - Qiskit Results ===\n";

    std::cout << "Mapping: ";

    for (int q : mapping)
        std::cout << q << ' ';

    std::cout << "\nDepth: " << result.depth
              << "\nGates: " << result.gates
              << "\nSWAPs: " << result.swaps
              << "\nRouting time: " << result.time << " s\n";

    if (params.schedule)
        std::cout << "Makespan: "
                  << result.makespan_seconds << " s\n";
    #endif
    return result;
}

int main(int argc, char* argv[])
{


    Py_Initialize();

    if (qk_import() != 0) {
        PyErr_Print();
        Py_Finalize();
        return 1;
    }

    std::string circuit_name;
    std::string topology = "melbourne";
    uint32_t grasp_seed = std::random_device{}();
    int iterations = 1;
    double alpha = 0.0;
    int workers = 1;
    HeuristicParameters params;
    bool minimize_swaps = false;
    int custom_num_trials = 1;

    // Help and usage
    if (argc < 2 ||
        std::string(argv[1]) == "-h" ||
        std::string(argv[1]) == "--help") {

        std::cout
            << "Usage: " << argv[0] << " [options]\n\n"
            << "Options:\n"
            << "  -c, --circuit <file.qasm>  Full path to QASM file\n"
            << "  -t, --topology           Topology (default: melbourne)\n"
            << "  -i, --iteration <n>      GRASP iterations (default: 1)\n"
            << "  -a, --alpha <value>      GRASP alpha [0,1] (default: 0)\n"
            << "  -w, --workers <n>        OpenMP workers (default: 1)\n"
            << "  -h, --help               Show this help message\n";

        return argc < 2 ? 1 : 0;
    }

    // Parse command-line arguments
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "-c" || arg == "--circuit") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing QASM file");

            circuit_name = argv[++i];
        }
        else if (arg == "-t" || arg == "--topology") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing backend");

            topology = argv[++i];
        }
        else if (arg == "-i" || arg == "--iteration") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing iterations");

            iterations = std::stoi(argv[++i]);
        }
        else if (arg == "-a" || arg == "--alpha") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing alpha");

            alpha = std::stod(argv[++i]);
        }
        else if (arg == "-w" || arg == "--workers") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing workers");

            workers = std::stoi(argv[++i]);
        }
        else if (arg == "--num-trials") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing num-trials");
                params.num_trials = std::stoul(argv[++i]);
        }
        else if (arg == "--sabre-seed") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing sabre-seed");

            params.sabre_seed = std::stoll(argv[++i]);
        }
        else if (arg == "--optimization-level") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing optimization-level");

            int level = std::stoi(argv[++i]);

            if (level < 0 || level > 3)
                throw std::runtime_error("Invalid optimization-level");

            params.optimization_level = static_cast<uint8_t>(level);
        }
        else if (arg == "--translate") {
            params.translate = true;
        }
        else if (arg == "--optimize") {
            params.optimize = true;
        }
        else if (arg == "--schedule") {
            params.translate = true;
            params.optimize = true;
            params.schedule = true;
        }
        else if (arg == "--scheduling") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing scheduling method");

            params.scheduling = argv[++i];
        }
        else if (arg == "--grasp-seed") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing grasp-seed");

            grasp_seed = std::stoul(argv[++i]);
        }
        else if (arg == "--depth") {
            minimize_swaps = false;
        }
        else if (arg == "--swaps") {
            minimize_swaps = true;
        }
        else if (arg == "--custom-num-trials") {
            if (i + 1 >= argc)
                throw std::runtime_error("Missing custom-num-trials");
            custom_num_trials = std::stoi(argv[++i]);

            if (custom_num_trials < 1)
                throw std::runtime_error("Invalid custom-num-trials");
        }
        else {
            throw std::runtime_error("Unknown argument: " + arg);
        }
    }

    // Validate arguments
    if (circuit_name.empty())
        throw std::runtime_error("Missing QASM file (-c)");

    if (iterations <= 0)
        throw std::runtime_error("Iterations must be greater than zero");

    if (workers <= 0)
        throw std::runtime_error("Workers must be greater than zero");

    if (alpha < 0.0 || alpha > 1.0)
        std::cerr << "Warning: alpha outside [0,1]\n";
    if (params.num_trials == 0)
    throw std::runtime_error("num-trials must be greater than zero");

    if (params.scheduling != "asap" && params.scheduling != "alap")
        throw std::runtime_error("Scheduling must be asap or alap");


    PythonTarget loaded = load_python_target(topology);

    
    if (!loaded.target)
    throw std::runtime_error("Could not load target");

    std::cout << "Physical qubits: "
          << qk_target_num_qubits(loaded.target)
          << "\n";

    ParsedCircuit circuit = parse_qasm(circuit_name);
    DistanceMatrix Dist = create_distance_matrix(loaded.target);

    if (circuit.n > static_cast<int>(Dist.size())) {
        throw std::runtime_error(
            "Circuit has more logical qubits than physical qubits"
        );
    }


    std::cout << "Circuit: " << circuit_name << '\n';
    std::cout << "Logical qubits: " << circuit.n << '\n';
    std::cout << "Physical qubits: " << Dist.size() << '\n';
    std::cout << "Gates: " << circuit.num_gates << '\n';
    std::cout << "GRASP iterations: " << iterations << '\n';
    std::cout << "Alpha: " << alpha << '\n';
    std::cout << "Workers: " << workers << '\n';
    std::cout << "Full pipeline? "  << params.schedule << '\n';
    std::cout << "Scheduler: "  << params.scheduling<< '\n';
    std::cout << "Minimize swaps: "  << minimize_swaps<< '\n';
    std::cout << "SABRE Trials -- qiskit): "  << params.num_trials<< '\n';
    std::cout << "SABRE Trials -- CUSTOM): "  << custom_num_trials<< '\n';
    std::cout << "SABRE seed: " << params.sabre_seed << '\n';
    std::cout << "GRASP seed: " << grasp_seed << '\n';

    FinalCostFunction final_fitness =
        [&Dist, &custom_num_trials, &params](
            const ParsedCircuit& qc,
            const std::vector<int>& mapping) -> int {
            return static_cast<int>(
                fitness_cpp(qc, mapping, Dist, custom_num_trials, params.sabre_seed)
            );
        };

    const uint32_t num_logical = static_cast<uint32_t>(circuit.n);

    QkCircuit* qiskit_circuit = create_qiskit_circuit(circuit);

    if (!qiskit_circuit)
        throw std::runtime_error("Could not create Qiskit circuit");

    QkDag* logical_dag = qk_circuit_to_dag(qiskit_circuit);

    if (!logical_dag) {
        qk_circuit_free(qiskit_circuit);
        throw std::runtime_error("Could not create logical DAG");
    }

    if (params.schedule)
        init_scheduling();

    MappingResult best_qiskit_result;
    std::vector<int> best_qiskit_mapping;
    bool has_qiskit_result = false;

    
    IterationCallback callback;

    if (params.schedule) {
        callback = [&](int iteration, const std::vector<int>& mapping) {

            MappingResult result = evaluate_grasp_iteration(
                iteration, mapping,
                logical_dag, loaded.target, loaded.owner,
                num_logical, params
            );

            if (!has_qiskit_result ||
                result.makespan_seconds < best_qiskit_result.makespan_seconds) {

                best_qiskit_result = result;
                best_qiskit_mapping = mapping;
                has_qiskit_result = true;
            }
        };
    }

//we propagte here the custom_num_trials though &
    CostFunction build_fitness =
        [&](const ParsedCircuit& c,
            const std::vector<int>& m,
            const DistanceMatrix& d) {
            return minimize_swaps
                ? fitness_cpp_gates(c, m, d, custom_num_trials, params.sabre_seed)
                : fitness_cpp(c, m, d, custom_num_trials, params.sabre_seed);
        };

    LocalCostFunction local_fitness =
        [&](const ParsedCircuit& c,
            const std::vector<int>& m,
            const DistanceMatrix& d) {
            return fitness_cpp_swap(c, m, d, custom_num_trials, params.sabre_seed);
        };


    // Execute GRASP
    auto start = std::chrono::steady_clock::now();

    auto [best_mapping, best_depth, best_nbgate] = GRASP(
        circuit,
        Dist,
        build_fitness,
        local_fitness,
        final_fitness,
        iterations,
        alpha,
        workers,
        callback,
        grasp_seed,
        minimize_swaps
    );

    

    auto end = std::chrono::steady_clock::now();

    const double elapsed =
        std::chrono::duration<double>(end - start).count();


    if (params.schedule && has_qiskit_result) {

    std::cout << "\n=== BEST MAKESPAN RESULTS ===\n";

    std::cout << "Best mapping: ";

    for (int q : best_qiskit_mapping)
        std::cout << q << ' ';

    std::cout << "\nBest makespan: "
              << best_qiskit_result.makespan_seconds << " s"
              << "\nDepth: " << best_qiskit_result.depth
              << "\nGates: " << best_qiskit_result.gates
              << "\nSWAPs: " << best_qiskit_result.swaps
              << '\n';
    }else{
        std::cout << "\n=== GRASP RESULTS ===\n";

        std::cout << "Best mapping: ";
        for (int q : best_mapping)
            std::cout << q << ' ';
        std::cout << "\nBest depth: " << best_depth;
        std::cout << "\nBest number of gates: " << best_nbgate;
    }
    std::cout<< "\nTotal time: " << elapsed << " seconds\n";

    qk_dag_free(logical_dag);
    qk_circuit_free(qiskit_circuit);

    return 0;
}
