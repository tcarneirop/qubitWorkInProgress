
#ifndef GRASP_LOCAL_SEARCH_HPP
#define GRASP_LOCAL_SEARCH_HPP


#include <algorithm>
#include <vector>
#include <tuple>
#include <functional>
#include <utility>
#include <cstdint>
#include <limits>
#include <chrono>
#include <array>
#include "../../qiskit_c/qasm_parser.hpp"
enum class LocalSearchType {
    Matrix,
    TwoChange,
    ThreeChange
};

using DistanceMatrix = std::vector<std::vector<double>>;


//let's pass a function as an argument
using CostFunction = std::function<double(
    const ParsedCircuit&,
    const std::vector<int>&,
    const DistanceMatrix&
)>;

using LocalCostFunction = std::function<std::pair<int, int>(
    const ParsedCircuit&,
    const std::vector<int>&,
    const DistanceMatrix&
)>;

using FinalCostFunction = std::function<int(
    const ParsedCircuit&,
    const std::vector<int>&
)>;

using IterationCallback = std::function<void(
    int,
    const std::vector<int>&
)>;



inline bool is_grasp_better(
    int depth_a, int gates_a,
    int depth_b, int gates_b,
    bool minimize_swaps
) {
    if (minimize_swaps)
        return (gates_a < gates_b) | 
            ((gates_a == gates_b) & (depth_a < depth_b));

    return (depth_a < depth_b) |
           ((depth_a == depth_b) & (gates_a < gates_b));
}


inline uint64_t pack_metrics(int depth, int gates)
{
    return (uint64_t(depth) << 32) | uint32_t(gates);
}

inline std::pair<int, int> unpack_metrics(uint64_t packed)
{
    return {
        static_cast<int>(packed >> 32),
        static_cast<int>(packed & 0xFFFFFFFFULL)
    };
}

struct GraspProgress {
    uint64_t best = pack_metrics(
        std::numeric_limits<int>::max(),
        std::numeric_limits<int>::max()
    );

    int rank;
    std::chrono::steady_clock::time_point start;
};

inline void report_improvement(
    GraspProgress& progress,
    int depth,
    int gates,
    bool minimize_swaps)
{
    uint64_t packed;

    #pragma omp atomic read relaxed
    packed = progress.best;

    auto [best_depth, best_gates] = unpack_metrics(packed);

    if (!is_grasp_better(
            depth, gates,
            best_depth, best_gates,
            minimize_swaps))
        return;

    #pragma omp critical(grasp_progress)
    {
        #pragma omp atomic read relaxed
        packed = progress.best;

        auto [current_depth, current_gates] = unpack_metrics(packed);

        if (is_grasp_better(
                depth, gates,
                current_depth, current_gates,
                minimize_swaps)) {

            #pragma omp atomic write relaxed
            progress.best = pack_metrics(depth, gates);

            const double elapsed =
                std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - progress.start
                ).count();

            std::cout << "IMPROVEMENT,"
                      << progress.rank << ','
                      << elapsed << ','
                      << depth << ','
                      << gates << '\n';
        }
    }
}

/*
/ greedy-smart-k-changes
/ adapted to the problem 
*/
inline std::tuple<std::vector<int>, int, int, bool>
GRASPlocal_search(
    const ParsedCircuit& circuit,
    const std::vector<int>& mapping,
    int cost,
    int nbgate,
    const DistanceMatrix& Dist,
    const LocalCostFunction& cost_func,
    bool minimize_swaps = false
)
{

    std::vector<int> best_neighbor = mapping;
    int best_cost = cost;
    int best_nbgate = nbgate;
    bool change = false;

    // Build the interaction frequency matrix
    const int n = static_cast<int>(mapping.size());
    std::vector<int> frequency_matrix(n * n, 0);

    for (int g = 0; g < circuit.num_gates; ++g) {
        const int i = circuit.gates_flat[2 * g];
        const int j = circuit.gates_flat[2 * g + 1];

        if (j == -1)
            continue;

        ++frequency_matrix[i * n + j];
        ++frequency_matrix[j * n + i];
    }

    // Order pairs by decreasing interaction frequency
    std::vector<int> pair_order;

    for (int i = 0; i < n * n; ++i)
        pair_order.push_back(i);

    std::sort(pair_order.begin(), pair_order.end(),
        [&](int a, int b) {
            return frequency_matrix[a] < frequency_matrix[b];
        });

    std::reverse(pair_order.begin(), pair_order.end());

    // Explore the neighborhood
    for (int index : pair_order) {

        if (frequency_matrix[index] == 0)
            continue;

        const int l0 = index / n;
        const int l1 = index % n;

        if (l0 == l1)
            continue;

        const int q0 = mapping[l0];

        // Physical neighbors of q0
        for (int s = 0; s < static_cast<int>(Dist.size()); ++s) {

            if (Dist[q0][s] != 1)
                continue;

            if (mapping[l1] == s)
                continue;

            std::vector<int> neighbor = mapping;

            auto it = std::find(
                mapping.begin(), mapping.end(), s
            );

            if (it != mapping.end()) {
                const size_t pos =
                    std::distance(mapping.begin(), it);

                neighbor[pos] = mapping[l1];
            }

            neighbor[l1] = s;

            auto [candidate_cost, candidate_nbgate] =
                cost_func(circuit, neighbor, Dist);

         if (is_grasp_better( candidate_cost, candidate_nbgate, best_cost, best_nbgate,minimize_swaps)) {
                best_cost = candidate_cost;
                best_nbgate = candidate_nbgate;
                best_neighbor = neighbor;
                change = true;
            }
        }

        // Stop after the first pair that produces an improvement
        if (change)
            break;
    }

    return {
        best_neighbor,
        best_cost,
        best_nbgate,
        change
    };
}



inline std::tuple<std::vector<int>, int, int, bool>
GRASP2change(
    const ParsedCircuit& circuit,
    const std::vector<int>& mapping,
    int cost,
    int nbgate,
    const DistanceMatrix& Dist,
    const LocalCostFunction& cost_func,
    bool minimize_swaps = false,
    bool recursive = false)
{
    std::vector<int> best_neighbor = mapping;
    std::vector<int> neighbor = mapping;

    int best_cost = cost;
    int best_nbgate = nbgate;
    bool change = false;

    const int n = static_cast<int>(mapping.size());

    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {

            std::swap(neighbor[i], neighbor[j]);

            auto [candidate_cost, candidate_nbgate] =
                cost_func(circuit, neighbor, Dist);

            if (is_grasp_better(
                    candidate_cost, candidate_nbgate,
                    best_cost, best_nbgate,
                    minimize_swaps)) {

                best_cost = candidate_cost;
                best_nbgate = candidate_nbgate;
                best_neighbor = neighbor;
                change = true;
                if (recursive) {

                    auto [rec_neighbor, rec_cost, rec_nbgate, rec_change] =
                        GRASP2change(
                            circuit,
                            best_neighbor,
                            best_cost,
                            best_nbgate,
                            Dist,
                            cost_func,
                            minimize_swaps,
                            recursive
                        );

                    if (rec_change) {
                        best_neighbor = std::move(rec_neighbor);
                        best_cost = rec_cost;
                        best_nbgate = rec_nbgate;
                    }
                }
            }

            std::swap(neighbor[i], neighbor[j]);
        }
    }

    return {
        best_neighbor,
        best_cost,
        best_nbgate,
        change
    };
}

inline std::tuple<std::vector<int>, int, int, bool>
GRASP3change(
    const ParsedCircuit& circuit,
    const std::vector<int>& mapping,
    int cost,
    int nbgate,
    const DistanceMatrix& Dist,
    const LocalCostFunction& cost_func,
    bool minimize_swaps = false,
    bool recursive = false)
{
    std::vector<int> best_neighbor = mapping;
    std::vector<int> neighbor = mapping;

    int best_cost = cost;
    int best_nbgate = nbgate;
    bool change = false;

    const int n = static_cast<int>(mapping.size());

    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            for (int k = j + 1; k < n; ++k) {

                std::array<int, 3> order = {0, 2, 1};
                const std::array<int, 3> positions = {i, j, k};

                do {
                    neighbor[i] = mapping[positions[order[0]]];
                    neighbor[j] = mapping[positions[order[1]]];
                    neighbor[k] = mapping[positions[order[2]]];

                    auto [candidate_cost, candidate_nbgate] =
                        cost_func(circuit, neighbor, Dist);

                    if (is_grasp_better(
                            candidate_cost, candidate_nbgate,
                            best_cost, best_nbgate,
                            minimize_swaps)) {

                        best_cost = candidate_cost;
                        best_nbgate = candidate_nbgate;
                        best_neighbor = neighbor;
                        change = true;
                        if (recursive) {
                            auto [rec_neighbor, rec_cost, rec_nbgate, rec_change] =
                                GRASP3change(
                                    circuit,
                                    best_neighbor,
                                    best_cost,
                                    best_nbgate,
                                    Dist,
                                    cost_func,
                                    minimize_swaps,
                                    recursive
                                );

                            if (rec_change) {
                                best_neighbor = std::move(rec_neighbor);
                                best_cost = rec_cost;
                                best_nbgate = rec_nbgate;
                            }
                        }

                    }

                } while (std::next_permutation(
                    order.begin(), order.end()
                ));

                neighbor[i] = mapping[i];
                neighbor[j] = mapping[j];
                neighbor[k] = mapping[k];
            }
        }
    }

    return {
        best_neighbor,
        best_cost,
        best_nbgate,
        change
    };
}

#endif