#ifndef GRASP_OPTIONS_HPP
#define GRASP_OPTIONS_HPP


#pragma once

#include <string>
#include <cstdint>
#include <random>



enum class LocalSearchType {
    Matrix,
    TwoChange,
    ThreeChange
};

struct GraspOptions {
    std::string circuit_name;
    std::string topology = "melbourne";

    uint32_t grasp_seed = std::random_device{}();

    int iterations = 1;
    double alpha = 0.0;
    int workers = 1;

    HeuristicParameters params;

    bool minimize_swaps = false;
    int custom_num_trials = 1;

    LocalSearchType local_search = LocalSearchType::Matrix;
};

#endif