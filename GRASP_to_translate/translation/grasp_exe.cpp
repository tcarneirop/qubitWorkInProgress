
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
#include <mpi.h>


#include "../../qiskit_c/qasm_parser.hpp"
#include "../../qiskit_c/topology_utils.hpp"
#include "../../qiskit_c/qiskit_circuit.hpp"
#include "../../qiskit_c/scheduling_utils.hpp"
#include "../../qiskit_c/circuit_metrics.hpp"
#include "../../qiskit_c/mapping_utils.hpp"
#include "grasp_options.hpp"
#include "grasp_report.hpp"
#include "grasp.hpp"

//RAYON_NUM_THREADS=8 mpirun -np 1  --bind-to none ./grasp_exe -c ../../NEW_Bechmark/sym9_146.qasm  -i 1000 -t boeblingen -a 0.6 -w 12 --optimization-level 2 --num-trials 20 --custom-num-trials 1 --schedule --scheduling asap
//
//Struct to get MPI results
struct {
    double makespan;
    int rank;
} local_best, global_best;

struct {
    double value;
    int rank;
} local_candidate, global_candidate;



int main(int argc, char* argv[])
{

    //MPI INIT
    int provided;

    MPI_Init_thread(
        &argc,
        &argv,
        MPI_THREAD_FUNNELED,
        &provided
    );

    if (provided < MPI_THREAD_FUNNELED) {
        std::cerr << "Insufficient MPI thread support\n";
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    int rank, size;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    std::cout << "Rank " << rank << " of " << size << '\n';
    //////////////////////////////////////////////

    if (argc < 2 ||
        std::string(argv[1]) == "-h" ||
        std::string(argv[1]) == "--help") {
        print_grasp_usage(argv[0]);
        return argc < 2 ? 1 : 0;
    }

    GraspOptions options = parse_grasp_args(argc, argv);

    auto& [circuit_name, topology, grasp_seed, iterations, alpha, workers,
       params, minimize_swaps, custom_num_trials, local_search] = options;

    Py_Initialize();

    if (qk_import() != 0) {
        PyErr_Print();
        Py_Finalize();
        return 1;
    }

    PythonTarget loaded = load_python_target(topology);


    if (!loaded.target)
    throw std::runtime_error("Could not load target");

    ParsedCircuit circuit = parse_qasm(circuit_name);
    DistanceMatrix Dist = create_distance_matrix(loaded.target);

    if (circuit.n > static_cast<int>(Dist.size())) {
        throw std::runtime_error(
            "Circuit has more logical qubits than physical qubits"
        );
    }


    if(rank == 0 ) print_grasp_configuration(options, circuit, Dist.size());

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
    //when everything is started, barrier, then we start to count time.
    MPI_Barrier(MPI_COMM_WORLD);

    const double start = MPI_Wtime();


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
        minimize_swaps,
        local_search,
        params.recursive,
        rank
    );

    //let's count time and get the time of the slowest rank -- this is the execution time
    const double local_elapsed = MPI_Wtime() - start;

    double global_elapsed = 0.0;
    grasp_mpi_get_results_and_print(
        start,
        rank,
        num_logical,
        params.schedule,
        minimize_swaps,
        has_qiskit_result,
        best_mapping,
        best_depth,
        best_nbgate,
        best_qiskit_mapping,
        best_qiskit_result
    );

    qk_dag_free(logical_dag);
    qk_circuit_free(qiskit_circuit);
    MPI_Finalize();

    return 0;
}
