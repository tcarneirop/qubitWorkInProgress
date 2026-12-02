#pragma once

#include <cstddef>
#include <cstdint>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <algorithm>

//./sabre_bench_topology.exe ../NEW_Bechmark/sym9_146.qasm --runs 10 --iterations 10 --topology melbourne --optimization-level 3 --pipeline 
//Best (min depth, then swaps, then time): run=90 seed=8329557078381862355 swaps=67 depth=281 seconds=0.00245751 makespan_seconds=0.00018501
//Best (min makespan): run=24 seed=8329557078381862289 swaps=64 depth=286 seconds=0.00238902 makespan_seconds=0.000176238


/* Common benchmark configuration. Other algorithms can reuse this structure
 * and ignore the SABRE-specific fields. */
struct BenchmarkOptions {
    
    std::string csv;
    std::string input;
    std::string topology = "albatroz";
    bool pipeline = false;
    std::size_t runs = 10;
    std::uint64_t seed = 42;
    double makespan_seconds = 0.0;
    std::uint64_t seed_step = 1;  // 0 repeats the same seed in every run
    std::size_t max_iterations = 4;
    std::size_t num_swap_trials = 20;
    std::size_t num_random_trials = 20;
    std::uint8_t optimization_level = 0;
    std::string scheduling = "asap";

};

/* One row per independent run. A later algorithm can reuse this type. */
struct BenchmarkResult {
    std::size_t run;
    std::uint64_t seed;
    double seconds;
    double pipeline_seconds;
    double makespan_seconds = 0.0;
    std::size_t instructions;
    std::size_t gates;
    std::size_t swaps;
    std::size_t depth;
};

inline void print_benchmark_usage(const char* exe) {
    std::cerr
        << "Usage: " << exe << " <file.qasm> [options]\n\n"

        << "Benchmark options:\n"
        << "  --runs N                Independent runs (default: 10)\n"
        << "  --seed N                First random seed (default: random)\n"
        << "  --seed-step N           Seed increment (default: 1)\n"
        << "  --topology NAME         Hardware topology (default: albatroz)\n"
        << "  --csv PATH              Write results to CSV\n\n"

        << "SABRE options:\n"
        << "  --iterations N          Forward/backward iterations (default: 4)\n"
        << "  --swap-trials N         Routing trials (default: 20)\n"
        << "  --random-trials N       Random layout trials (default: 20)\n\n"

        << "Pipeline options:\n"
        << "  --pipeline              Enable full transpilation pipeline\n"
        << "  --optimization-level N  Optimization level [0-3] (default: 0)\n"
        << "  --scheduling METHOD     asap or alap (default: asap)\n\n"

        << "Example:\n  "
        << exe
        << " ../NEW_Bechmark/sym9_146.qasm"
        << " --runs 10 --iterations 10 --topology melbourne"
        << " --optimization-level 3 --pipeline\n";
}
/* Strict unsigned-integer parsing: reject negative values and trailing text. */
inline std::uint64_t parse_uint(const std::string& value, const std::string& flag) {
    if (value.empty() || value[0] == '-') {
        throw std::invalid_argument("Invalid value for " + flag + ": " + value);
    }
    std::size_t used = 0;
    unsigned long long n = std::stoull(value, &used, 10);
    if (used != value.size()) {
        throw std::invalid_argument("Invalid value for " + flag + ": " + value);
    }
    return static_cast<std::uint64_t>(n);
}

inline std::size_t checked_size(std::uint64_t value, const std::string& flag) {
    if (value > std::numeric_limits<std::size_t>::max()) {
        throw std::out_of_range("Value too large for " + flag);
    }
    return static_cast<std::size_t>(value);
}

/* Parse CLI options without depending on an external argument parser. */
inline BenchmarkOptions parse_benchmark_args(int argc, char* argv[]) {


 

    if (argc < 2)
        throw std::invalid_argument("Missing QASM filename");

    BenchmarkOptions opt;
    bool seed_provided = false;

    opt.input = argv[1];

    

    if (opt.input.rfind("--", 0) == 0) {
        throw std::invalid_argument("Expected QASM filename first");
    }

    for (int i = 2; i < argc; ++i) {
        std::string flag = argv[i];

        if (flag == "--pipeline") {
            opt.pipeline = true;
            continue;
        }

        if (i + 1 >= argc)
            throw std::invalid_argument("Missing value for " + flag);

        std::string value = argv[++i];

        if (flag == "--runs")
            opt.runs = checked_size(parse_uint(value, flag), flag);

        else if (flag == "--seed") {
            opt.seed = parse_uint(value, flag);
            seed_provided = true;
        }
        else if (flag == "--optimization-level") {
            auto level = parse_uint(value, flag);

            if (level > 3)
                throw std::invalid_argument(
                    "Optimization level must be between 0 and 3"
                );

            opt.optimization_level = static_cast<std::uint8_t>(level);
        } 
        else if (flag == "--topology") {
            opt.topology = value;
        }
        else if (flag == "--csv") {
            opt.csv = value;
        }
        else if (flag == "--scheduling") {
            if (value != "asap" && value != "alap") throw std::invalid_argument("Scheduling must be asap or alap");
            opt.scheduling = value;
        }
        else if (flag == "--iterations")
            opt.max_iterations = checked_size(parse_uint(value, flag), flag);
        else if (flag == "--swap-trials")
            opt.num_swap_trials = checked_size(parse_uint(value, flag), flag);
        else if (flag == "--random-trials")
            opt.num_random_trials = checked_size(parse_uint(value, flag), flag);
        else if (flag == "--seed-step")
            opt.seed_step = parse_uint(value, flag);
        else
            throw std::invalid_argument("Unknown argument: " + flag);


    }


    if (!opt.runs || !opt.max_iterations ||
        !opt.num_swap_trials || !opt.num_random_trials) {
        throw std::invalid_argument(
            "Runs, iterations and trial counts must be positive"
        );
    }

    /* Generate a seed when none was explicitly provided. */
    if (!seed_provided) {
        std::random_device rd;

        opt.seed =
            (static_cast<std::uint64_t>(rd()) << 32) |
             static_cast<std::uint64_t>(rd());
    }

    /* Check seed + (runs-1) * seed_step without unsigned overflow. */
    if (opt.seed_step && opt.runs > 1 &&
        (opt.runs - 1 >
         (std::numeric_limits<std::uint64_t>::max() - opt.seed) /
         opt.seed_step)) {
        throw std::out_of_range("Seed sequence would overflow uint64_t");
    }

    return opt;
}

inline void write_benchmark_rows(
    std::ostream& out,
    const std::vector<BenchmarkResult>& results)
{
    const auto old_precision = out.precision();

    out << "run,seed,seconds,pipeline_seconds,instructions,gates,swaps,depth,makespan_seconds\n";

    out << std::setprecision(17);

    for (const auto& r : results)
        out << r.run << ','
            << r.seed << ','
            << r.seconds << ','
            << r.pipeline_seconds << ','
            << r.instructions << ','
            << r.gates << ','
            << r.swaps << ','
            << r.depth << ','
            << r.makespan_seconds << '\n';

    out.precision(old_precision);
}
inline void print_benchmark_results(
    const std::vector<BenchmarkResult>& results)
{
    if (results.empty())
        return;

    std::cout << "\n=== INDIVIDUAL RUNS ===\n";

    write_benchmark_rows(std::cout, results);

    const auto old_flags = std::cout.flags();
    const auto old_precision = std::cout.precision();

    const bool has_pipeline = std::any_of(
        results.begin(), results.end(),
        [](const BenchmarkResult& r) {
            return r.pipeline_seconds > 0.0;
        }
    );

    const bool has_makespan = std::any_of(
        results.begin(), results.end(),
        [](const BenchmarkResult& r) {
            return r.makespan_seconds > 0.0;
        }
    );

    // Summary statistics
    auto report = [&](const char* name, auto extract) {
        double sum = 0.0;

        for (const auto& r : results)
            sum += extract(r);

        const double mean = sum / results.size();

        double squared = 0.0;

        for (const auto& r : results) {
            const double delta = extract(r) - mean;
            squared += delta * delta;
        }

        const double sd = results.size() > 1
            ? std::sqrt(squared / (results.size() - 1))
            : 0.0;

        std::cout << std::left  << std::setw(24) << name
                  << std::right << std::setw(18) << mean
                  << std::setw(18) << sd << '\n';
    };

    std::cout << "\n=== BENCHMARK SUMMARY ("
              << results.size() << " runs) ===\n\n";

    std::cout << std::left  << std::setw(24) << "Metric"
              << std::right << std::setw(18) << "Mean"
              << std::setw(18) << "Std. dev." << '\n'
              << std::string(60, '-') << '\n';

    std::cout << std::fixed << std::setprecision(8);

    report("SABRE time (s)",
        [](const BenchmarkResult& r) { return r.seconds; });

    if (has_pipeline)
        report("Pipeline time (s)",
            [](const BenchmarkResult& r) {
                return r.pipeline_seconds;
            });

    std::cout << std::setprecision(2);

    report("SWAP count",
        [](const BenchmarkResult& r) { return double(r.swaps); });

    report("Gate count",
        [](const BenchmarkResult& r) { return double(r.gates); });

    report("Depth",
        [](const BenchmarkResult& r) { return double(r.depth); });

    if (has_makespan) {
        std::cout << std::setprecision(8);

        report("Makespan (s)",
            [](const BenchmarkResult& r) {
                return r.makespan_seconds;
            });
    }

    // Best solution by depth
    const auto best_depth = std::min_element(
        results.begin(), results.end(),
        [](const BenchmarkResult& a, const BenchmarkResult& b) {
            if (a.depth != b.depth)
                return a.depth < b.depth;

            if (a.swaps != b.swaps)
                return a.swaps < b.swaps;

            return a.seconds < b.seconds;
        });

    // Best solution by SWAP count
    const auto best_swaps = std::min_element(
        results.begin(), results.end(),
        [](const BenchmarkResult& a, const BenchmarkResult& b) {
            if (a.swaps != b.swaps)
                return a.swaps < b.swaps;

            if (a.depth != b.depth)
                return a.depth < b.depth;

            return a.seconds < b.seconds;
        });

    // Best solution by makespan
    const auto best_makespan = std::min_element(
        results.begin(), results.end(),
        [](const BenchmarkResult& a, const BenchmarkResult& b) {
            if (a.makespan_seconds <= 0.0)
                return false;

            if (b.makespan_seconds <= 0.0)
                return true;

            return a.makespan_seconds < b.makespan_seconds;
        });

    // Best solutions table
    auto row = [&](const char* name, auto extract) {
        std::cout << std::left << std::setw(24) << name
                  << std::right
                  << std::setw(22) << extract(*best_depth)
                  << std::setw(22) << extract(*best_swaps);

        if (has_makespan)
            std::cout << std::setw(22) << extract(*best_makespan);

        std::cout << '\n';
    };

    std::cout << "\n=== BEST SOLUTIONS ===\n\n";

    std::cout << std::left << std::setw(24) << "Metric"
          << std::right
          << std::setw(22) << "Best by depth"
          << std::setw(22) << "Best by SWAPs"
          << std::setw(22) << "Best by gates";

if (has_makespan)
    std::cout << std::setw(22) << "Best by makespan";

std::cout << '\n'
          << std::string(has_makespan ? 112 : 90, '-')
          << '\n';

    row("Run", [](const BenchmarkResult& r) { return r.run; });
    row("Seed", [](const BenchmarkResult& r) { return r.seed; });
    row("SWAP count", [](const BenchmarkResult& r) { return r.swaps; });
    row("Gate count", [](const BenchmarkResult& r) { return r.gates; });
    row("Depth", [](const BenchmarkResult& r) { return r.depth; });

    std::cout << std::setprecision(8);

    row("SABRE time (s)",
        [](const BenchmarkResult& r) { return r.seconds; });

    if (has_pipeline)
        row("Pipeline time (s)",
            [](const BenchmarkResult& r) {
                return r.pipeline_seconds;
            });

    if (has_makespan)
        row("Makespan (s)",
            [](const BenchmarkResult& r) {
                return r.makespan_seconds;
            });

    std::cout.flags(old_flags);
    std::cout.precision(old_precision);
}

inline void write_benchmark_csv(const std::string& path, const std::vector<BenchmarkResult>& results)
{
    if (path.empty()) return;

    std::ofstream out(path);

    if (!out)
        throw std::runtime_error("Cannot open CSV output: " + path);

    out << "run,seed,seconds,pipeline_seconds,instructions,gates,swaps,depth,makespan_seconds\n";

    out << std::setprecision(17);

    for (const auto& r : results)
        out << r.run << ','
            << r.seed << ','
            << r.seconds << ','
            << r.pipeline_seconds << ','
            << r.instructions << ','
            << r.gates << ','
            << r.swaps << ','
            << r.depth << ','
            << r.makespan_seconds << '\n';

    if (!out)
        throw std::runtime_error("Error writing CSV: " + path);
}
