#ifndef GRASP_OPTIONS_HPP
#define GRASP_OPTIONS_HPP

#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include "../../qiskit_c/heuristic_parameters.hpp"
#include "grasp_local_search.hpp"

struct GraspOptions {
    std::string circuit_name;
    std::string topology = "melbourne";
    std::uint32_t grasp_seed = std::random_device{}();
    int iterations = 1;
    double alpha = 0.0;
    int workers = 1;
    HeuristicParameters params;
    bool minimize_swaps = false;
    int custom_num_trials = 1;
    LocalSearchType local_search = LocalSearchType::Matrix;
};

inline void print_grasp_usage(const char* exe) {
    std::cout
        << "Usage: " << exe << " [options]\n\n"
        << "GRASP options:\n"
        << "  -c, --circuit FILE       QASM input file (required)\n"
        << "  -t, --topology NAME      Topology (default: melbourne)\n"
        << "  -i, --iteration N        GRASP iterations (default: 1)\n"
        << "  -a, --alpha VALUE        GRASP alpha [0,1] (default: 0)\n"
        << "  -w, --workers N          OpenMP workers (default: 1)\n"
        << "  --grasp-seed N           GRASP seed (default: random)\n"
        << "  --swaps                  Minimize custom SABRE gate count\n\n"
        << "SABRE options:\n"
        << "  --sabre-seed N           Shared SABRE seed\n"
        << "  --custom-num-trials N    Custom SABRE trials (default: 1)\n"
        << "  --num-trials N           Qiskit SABRE routing trials\n\n"
        << "Qiskit pipeline options:\n"
        << "  --translate              Set translation flag\n"
        << "  --optimize               Set optimization flag\n"
        << "  --schedule               Enable full pipeline and makespan selection\n"
        << "  --optimization-level N   Optimization level [0,3]\n"
        << "  --scheduling METHOD      asap or alap\n"
        << "  --local-search METHOD    matrix, 2 or 3 (default: matrix)\n"
        << "  --recursive              Enable recursive 2-change and 3-change\n"
        << "  -h, --help               Show this help message\n\n"
        << "Example:\n  RAYON_NUM_THREADS=8 " << exe
        << " -c ../../NEW_Bechmark/sym9_148.qasm -i 50"
        << " -t boeblingen -a 0.6 -w 4 --optimization-level 2"
        << " --num-trials 20 --custom-num-trials 5"
        << " --schedule --scheduling asap --swaps\n";

}

inline GraspOptions parse_grasp_args(int argc, char* argv[]) {

    GraspOptions opt;
    auto& [circuit_name, topology, grasp_seed, iterations, alpha, workers,
       params, minimize_swaps, custom_num_trials, local_search] = opt;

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

            params.optimization_level = static_cast<std::uint8_t>(level);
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
        else if (arg == "--local-search") {
        if (i + 1 >= argc)
            throw std::runtime_error("Missing local-search");

        const std::string value = argv[++i];

        if (value == "matrix")
            local_search = LocalSearchType::Matrix;
        else if (value == "2")
            local_search = LocalSearchType::TwoChange;
        else if (value == "3")
            local_search = LocalSearchType::ThreeChange;
        else
            throw std::runtime_error("Invalid local-search");
        }
        else if (arg == "--recursive") {
            params.recursive = true;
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

    return opt;
}

#endif