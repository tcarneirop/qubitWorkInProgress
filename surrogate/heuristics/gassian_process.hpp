#ifndef GAUSSIAN_PROCESS_HPP
#define GAUSSIAN_PROCESS_HPP

#include <gp.h>
#include <rprop.h>
#include <Eigen/Dense>
#include <cmath>

class GaussianProcessSurrogate {

private:

    libgp::GaussianProcess gp;

public:

    GaussianProcessSurrogate(
        double length_scale = 1.0,
        double signal_std   = 1.0,
        double noise_std    = 0.0183156389
    ) : gp(3, "CovSum ( CovSEiso, CovNoise)")
    {
        Eigen::VectorXd params(3);

        params << std::log(length_scale),
                  std::log(signal_std),
                  std::log(noise_std);

        gp.covf().set_loghyper(params);
    }

        // Add an observation with a real makespan.
    void add_observation(
        unsigned int depth,
        unsigned int gates,
        unsigned int swaps,
        double makespan_seconds)
    {
        double x[] = {
            depth / 1000.0,
            gates / 1000.0,
            swaps / 1000.0
        };

        gp.add_pattern(x, makespan_seconds * 1000.0);
    }

};

#endif