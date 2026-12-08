#ifndef H_PAR_HPP
#define H_PAR_HPP

#include <iostream>
#include <string>
#include <random>
#include <cstdint>
#include <cstddef>
#include <stdexcept>
#include <cstdlib>
#include <CLI/CLI.hpp>

struct HeuristicParameters {
    std::string qasmfile;
    size_t num_trials = 5;
    uint32_t seed = std::random_device{}();
    int64_t sabre_seed = std::random_device{}();
    size_t heuristic = 2;
    uint8_t optimization_level = 0;
    bool translate = false;
    bool optimize = false;
    bool schedule = false;
    std::string scheduling = "asap";
    std::string topology = "montreal";
    bool recursive = false;
    unsigned int num_rand_sols = 1;
    unsigned int num_rand_sols_chosen = 1;
    bool minimize_swaps = false;
    // Gaussian Process parameters.
    bool use_gp = false;
    unsigned int gp_initial_samples = 30;
    unsigned int gp_eval_period = 5;
    unsigned int gp_opt_period = 3;


};

inline void print_heuristic_results(std::vector<uint32_t> initial_mapping,  
    MappingResult initial_result, std::vector<uint32_t> best_mapping,
    MappingResult best_result,
    const HeuristicParameters &params, 
    size_t evaluations,
    double total_routing_time,
    double total_time,
    uint32_t num_logical
    ){
    
        /*
         * Step 6: Report the best result.
         */
        std::cout << "\n=== HEURISTIC RESULTS ===\n";


        std::cout << "Initial mapping: ";
        print_mapping(initial_mapping,num_logical);
        std::cout << "Initial depth: "
                  << initial_result.depth << "\n";
        std::cout << "Initial gates: "
          << initial_result.gates << "\n";
        std::cout << "Initial SWAPs: "
                  << initial_result.swaps << "\n";
        if (params.schedule) std::cout << std::fixed << std::setprecision(10)
          << "Initial makespan (s): "
          << initial_result.makespan_seconds
          << std::defaultfloat << std::setprecision(6) << '\n';

        std::cout << "\n====================\n";
        
        std::cout << "Best mapping: ";
        print_mapping(best_mapping,num_logical);
        std::cout << "Best depth: "
                  << best_result.depth << "\n";
        std::cout << "Best gates: "
          << best_result.gates << "\n";
        std::cout << "Best SWAPs: "
                  << best_result.swaps << "\n";
        if (params.schedule) std::cout << std::fixed << std::setprecision(10)
          << "Best makespan (s): "
          << best_result.makespan_seconds
          << std::defaultfloat << std::setprecision(6) << '\n';

    
        std::cout << "\n====================\n";
        std::cout << "Neighbors evaluated: "
                  << evaluations << "\n";
        std::cout << "Total SABRE Routing time: "
                  << total_routing_time << " seconds\n";
        std::cout << "Total heuristic evaluation time: "
          << total_time << " seconds\n";


}


inline void print_parmeters(const HeuristicParameters &params){

    std::cout<<"\nPARAMETERS: \n";
    std::cout << "Topology: " << params.topology << "\n";

    std::cout << "Heuristic: "
          << ( params.heuristic == 2 ? "2-change" : "3-change") << "\n";
    std::cout << "Mapping seed: " <<  params.seed << "\n";
    std::cout << "SABRE seed: " <<  params.sabre_seed << "\n";
    std::cout << "SABRE Routing trials: " <<  params.num_trials << "\n";
    std::cout << "Optimization level: "
            << static_cast<unsigned int>(params.optimization_level) << "\n";
    std::cout << "Translating in the pipeline: "
            << ( params.translate ? "Yes" : "No") << "\n";
    std::cout << "Optimizing in the pipeline: "
            << ( params.optimize ? "Yes" : "No") << "\n";
    std::cout << "Scheduling in the pipeline: "
            << ( params.schedule ? "Yes" : "No") << "\n";
    std::cout << "Scheduler: "
            << ( params.schedule ? params.scheduling : "No") << "\n";
    std::cout << "Recursive search: "
          << (params.recursive ? "Yes" : "No") << "\n";
    std::cout << "Objective: "
          << (params.schedule ? "Makespan" : params.minimize_swaps ? "SWAPs" : "Depth")
          << '\n';
    std::cout << "Gaussian Process: "
          << (params.use_gp ? "Yes" : "No") << '\n';

    if (params.use_gp) {
        std::cout << "GP initial samples: "
                << params.gp_initial_samples << '\n';

        std::cout << "GP evaluation period: "
                << params.gp_eval_period << '\n';

        std::cout << "GP optimization period: "
                << params.gp_opt_period << '\n';
    }


    std::cout<<"############################################\n\n";

}

inline HeuristicParameters parameters_reading(int argc, char* argv[]) {

    HeuristicParameters params;

    CLI::App app{"Surrogate-assisted qubit mapping"};

    app.add_option("--qasmfile", params.qasmfile)
        ->required();

    app.add_option("--heuristic", params.heuristic)
        ->check(CLI::IsMember({2, 3}));

    app.add_option("--sabre-runs", params.num_trials)
        ->check(CLI::PositiveNumber);

    app.add_option("--topology", params.topology);

    app.add_option("--optimization-level", params.optimization_level)
        ->check(CLI::Range(0, 3));

    app.add_flag("--translate", params.translate);
    app.add_flag("--optimize", params.optimize);
    app.add_flag("--schedule", params.schedule);
    app.add_flag("--recursive", params.recursive);

    app.add_option("--scheduling", params.scheduling)
        ->check(CLI::IsMember({"asap", "alap"}));

    app.add_option("--mapping-seed", params.seed);
    app.add_option("--sabre-seed", params.sabre_seed);

    app.add_option("--num-rand-sols", params.num_rand_sols)
        ->check(CLI::PositiveNumber);

    app.add_option("--num-rand-sols-chosen", params.num_rand_sols_chosen)
        ->check(CLI::PositiveNumber);
    
    app.add_flag("--swaps", params.minimize_swaps,
             "Minimize SWAP count instead of depth");
    
    app.add_flag("--gp", params.use_gp,
             "Enable Gaussian Process surrogate");

    app.add_option("--gp-initial-samples", params.gp_initial_samples,
                "Number of initial real makespan evaluations")
        ->check(CLI::PositiveNumber);

    app.add_option("--gp-eval-period", params.gp_eval_period,
                "Iterations between real makespan evaluations")
        ->check(CLI::PositiveNumber);

    app.add_option("--gp-opt-period", params.gp_opt_period,
                "New observations between hyperparameter optimizations")
        ->check(CLI::PositiveNumber);

    try {
        app.parse(argc, argv);

        if (params.num_rand_sols_chosen > params.num_rand_sols)
            throw CLI::ValidationError(
                "--num-rand-sols-chosen",
                "Cannot exceed --num-rand-sols"
            );

        if (params.schedule && (!params.translate || !params.optimize))
            throw CLI::ValidationError(
                "--schedule",
                "Scheduling requires translation and optimization"
            );
        
        if (params.use_gp && !params.schedule)
            throw CLI::ValidationError(
            "--gp", "Gaussian Process requires scheduling"
            );

        if (params.use_gp &&
            params.gp_initial_samples > params.num_rand_sols)
            throw CLI::ValidationError(
            "--gp-initial-samples",
            "Cannot exceed --num-rand-sols"
        );

    } catch (const CLI::ParseError& e) {
        std::exit(app.exit(e));
    }

    return params;
}

#endif