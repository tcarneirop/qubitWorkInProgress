#ifndef GRASP_REPORT_HPP
#define GRASP_REPORT_HPP

#include <cstddef>
#include <iostream>
#include <vector>
#include "grasp_options.hpp"
#include <mpi.h>
#include "../../qiskit_c/qasm_parser.hpp"
#include "../../qiskit_c/mapping_utils.hpp"



inline void print_grasp_configuration(
    const GraspOptions& options,
    const ParsedCircuit& circuit,
    std::size_t physical_qubits)
{

    const auto& params = options.params;
    const char* local_search_name = "Unknown";

    switch (options.local_search) {
        case LocalSearchType::Matrix:
            local_search_name = "Matrix";
            break;
        case LocalSearchType::TwoChange:
            local_search_name = "2-change";
            break;
        case LocalSearchType::ThreeChange:
            local_search_name = "3-change";
            break;
    }


    std::cout << "\n=== GRASP CONFIGURATION ===\n"
            << "Circuit: " << options.circuit_name << '\n'
            << "Topology: " << options.topology << '\n'
            << "Logical qubits: " << circuit.n << '\n'
            << "Physical qubits: " << physical_qubits << '\n'
            << "Original gates: " << circuit.num_gates << '\n'
            << "GRASP iterations: " << options.iterations << '\n'
            << "Alpha: " << options.alpha << '\n'
            << "Workers: " << options.workers << '\n'
            << "Objective: " << (options.minimize_swaps ? "Gate count" : "Depth") << '\n'
            << "Custom SABRE trials: " << options.custom_num_trials << '\n'
            << "Qiskit SABRE trials: " << params.num_trials << '\n'
            << "SABRE seed: " << params.sabre_seed << '\n'
            << "GRASP seed: " << options.grasp_seed << '\n'
            << "Local search: " << local_search_name << '\n'
            << "Recursive: " << (params.recursive ? "Yes" : "No") << '\n'
            << "Full pipeline: " << (params.schedule ? "Yes" : "No") << '\n';

    if (params.schedule) {
        std::cout << "Optimization level: "
                  << static_cast<int>(params.optimization_level) << '\n'
                  << "Scheduler: " << params.scheduling << '\n';
    }

}

inline void print_grasp_mapping(const std::vector<int>& mapping)
{
    std::cout << "Best mapping: ";
    for (int q : mapping)
        std::cout << q << ' ';
    std::cout << '\n';
}

inline void print_grasp_results(
    const std::vector<int>& mapping,
    int depth,
    int gates,
    double elapsed,
    int rank = 0)
{
    std::cout << "\n=== GRASP RESULTS: "<< rank <<" ===\n";
    print_grasp_mapping(mapping);
    std::cout << "Best depth: " << depth << '\n'
              << "Best number of gates: " << gates << '\n'
              << "Total time: " << elapsed << " seconds\n";
}

inline void print_grasp_pipeline_results(
    const std::vector<int>& mapping,
    const MappingResult& result,
    double elapsed,
    int rank = 0)
{
    std::cout << "\n=== BEST MAKESPAN RESULTS: "<< rank <<" ===\n";
    print_grasp_mapping(mapping);
    std::cout << "Best makespan: " << result.makespan_seconds << " s\n"
              << "Depth: " << result.depth << '\n'
              << "Gates: " << result.gates << '\n'
              << "SWAPs: " << result.swaps << '\n'
              << "Total time: " << elapsed << " seconds\n";
}

inline void grasp_mpi_get_results_and_print(
    const double start,
    const int rank,
    const uint32_t num_logical,
    const bool scheduled,
    const bool minimize_swaps,
    const bool has_qiskit_result,
    const std::vector<int>& best_mapping,
    const int best_depth,
    const int best_nbgate,
    const std::vector<int>& best_qiskit_mapping,
    const MappingResult& best_qiskit_result)
{
    // Get the execution time of the slowest rank.
    const double local_elapsed = MPI_Wtime() - start;

    double global_elapsed = 0.0;

    MPI_Reduce(
        &local_elapsed,
        &global_elapsed,
        1,
        MPI_DOUBLE,
        MPI_MAX,
        0,
        MPI_COMM_WORLD
    );

    // Print local results.
    if (scheduled && has_qiskit_result) {
        print_grasp_pipeline_results(
            best_qiskit_mapping,
            best_qiskit_result,
            local_elapsed,
            rank
        );
    } else {
        print_grasp_results(
            best_mapping,
            best_depth,
            best_nbgate,
            local_elapsed,
            rank
        );
    }

    // Select local metrics according to the execution mode.
    const double local_makespan =
        scheduled ? best_qiskit_result.makespan_seconds : 0.0;

    uint64_t local_metrics[3] = {
        scheduled ? uint64_t(best_qiskit_result.depth) : uint64_t(best_depth),
        scheduled ? uint64_t(best_qiskit_result.gates) : uint64_t(best_nbgate),
        scheduled ? uint64_t(best_qiskit_result.swaps) : 0
    };

    const auto& local_mapping =
        scheduled ? best_qiskit_mapping : best_mapping;

    struct {
        double value;
        int rank;
    } local_candidate, global_candidate;

    // Primary selection criterion.
    if (scheduled) {
        local_candidate.value = local_makespan;
    } else {
        local_candidate.value =
            minimize_swaps ? local_metrics[1] : local_metrics[0];
    }

    local_candidate.rank = rank;

    MPI_Allreduce(
        &local_candidate,
        &global_candidate,
        1,
        MPI_DOUBLE_INT,
        MPI_MINLOC,
        MPI_COMM_WORLD
    );

    // Secondary criterion for GRASP without scheduling.
    if (!scheduled) {
        local_candidate.value =
            local_candidate.value == global_candidate.value
            ? double(minimize_swaps ? local_metrics[0] : local_metrics[1])
            : std::numeric_limits<double>::infinity();

        MPI_Allreduce(
            &local_candidate,
            &global_candidate,
            1,
            MPI_DOUBLE_INT,
            MPI_MINLOC,
            MPI_COMM_WORLD
        );
    }

    const int best_rank = global_candidate.rank;

    // Retrieve the global best solution.
    std::vector<int> global_mapping(num_logical);
    uint64_t global_metrics[3] = {};
    double global_makespan = 0.0;

    if (rank == best_rank) {
        global_mapping = local_mapping;

        global_metrics[0] = local_metrics[0];
        global_metrics[1] = local_metrics[1];
        global_metrics[2] = local_metrics[2];

        global_makespan = local_makespan;
    }

    MPI_Bcast(
        global_mapping.data(), num_logical,
        MPI_INT, best_rank, MPI_COMM_WORLD
    );

    MPI_Bcast(
        global_metrics, 3,
        MPI_UINT64_T, best_rank, MPI_COMM_WORLD
    );

    MPI_Bcast(
        &global_makespan, 1,
        MPI_DOUBLE, best_rank, MPI_COMM_WORLD
    );

    // Print global results on rank 0.
    if (rank == 0) {
        std::cout << "\n=== GLOBAL RESULTS ===\n";

        std::cout << "Best rank: " << best_rank << '\n';

        std::cout << "Best mapping: ";

        for (int q : global_mapping)
            std::cout << q << ' ';

        std::cout << "\nBest makespan: " << global_makespan << " s"
                  << "\nDepth: " << global_metrics[0]
                  << "\nGates: " << global_metrics[1]
                  << "\nSWAPs: " << global_metrics[2]
                  << "\nTotal execution time: "
                  << global_elapsed << " seconds\n";
    }
}
#endif