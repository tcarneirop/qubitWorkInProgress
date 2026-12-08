#ifndef RANDOM_TOPOLOGY_HPP
#define RANDOM_TOPOLOGY_HPP

#include <vector>
#include <numeric>
#include <algorithm>
#include <random>
#include <set>
#include <cstdint>
#include <stdexcept>

#include <Python.h>
#include "surrogate_parameters.hpp"

#include "../../qiskit_c/mapping_utils.hpp"

struct RandomSolution {
    std::vector<uint32_t> mapping;
    MappingResult result;
};

inline std::vector<std::vector<uint32_t>> generate_random_mappings(
    const uint32_t num_physical,
    const uint32_t num_logical,
    const unsigned int num_rand_sols,
    std::mt19937& rng)
{
    std::vector<std::vector<uint32_t>> solutions;
    solutions.reserve(num_rand_sols);

    std::set<std::vector<uint32_t>> generated;

    std::vector<uint32_t> mapping(num_physical);

    while (solutions.size() < num_rand_sols) {

        std::iota(mapping.begin(), mapping.end(), 0);

        std::shuffle(mapping.begin(), mapping.end(), rng);

        // Only logical positions determine mapping uniqueness.
        std::vector<uint32_t> logical_mapping(
            mapping.begin(),
            mapping.begin() + num_logical
        );

        if (generated.insert(logical_mapping).second)
            solutions.push_back(mapping);
    }

    return solutions;
}

inline std::vector<RandomSolution> evaluate_random_mappings(
    const QkDag* logical_dag,
    const QkTarget* target,
    const std::vector<std::vector<uint32_t>>& mappings,
    uint32_t num_logical,
    const HeuristicParameters& params,
    PyObject* py_target)
{
    std::vector<RandomSolution> solutions;
    solutions.reserve(mappings.size());

    for (const auto& mapping : mappings) {

        MappingResult result{};

        if (!evaluate_mapping(
                logical_dag, target, mapping,
                num_logical, result,
                params.sabre_seed, params.num_trials,
                params.optimization_level,
                params.translate, params.optimize,
                params.schedule, py_target,
                params.scheduling.c_str())) {

            throw std::runtime_error(
                "Random mapping evaluation failed"
            );
        }

        solutions.push_back({mapping, result});
    }

    // Sort solutions according to the current objective.
    std::stable_sort(
        solutions.begin(),
        solutions.end(),
        [&params](const RandomSolution& a,
                  const RandomSolution& b) {
                return is_better(
                    a.result, 
                    b.result,
                    params.schedule,
                    params.minimize_swaps
                );

        }
    );

    return solutions;
}

#endif