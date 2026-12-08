#include <gp.h>
#include <Eigen/Dense>
#include <iostream>
#include <cmath>
#include <rprop.h>

int main()
{

    //dimension, 
    //CovSum	Soma das funções de covariância
    //CovSEiso	Squared Exponential Isotropic -- tries to get the relation between two inputs
        //hypotesis -- similar solutions will have simular makespans
    //CovNoise	Componente de ruído independente == maybe the makespans are not completly described by the func we are trying to learn

    libgp::GaussianProcess gp(
        3, "CovSum ( CovSEiso, CovNoise)"
    );

    //Hyperparametros

    // Gaussian Process hyperparameters.
    const double length_scale = 1.0;
    const double signal_std   = 1.0;
    const double noise_std    = 0.0183156389;

    // libgp expects hyperparameters in natural logarithmic space.
    Eigen::VectorXd params(3);

    params << std::log(length_scale),
            std::log(signal_std),
            std::log(noise_std);

    gp.covf().set_loghyper(params);


    // Normalized features: depth, gates, swaps.
    // Makespan expressed in milliseconds.

    //training data, solution divided by 1000

    double x1[] = {0.333, 0.660, 0.093};
    double x2[] = {0.300, 0.600, 0.070};
    double x3[] = {0.350, 0.690, 0.100};
    double x4[] = {0.280, 0.580, 0.060};

    //now, for each vector, we add a makespan value
    gp.add_pattern(x1, 0.223);
    gp.add_pattern(x2, 0.200);
    gp.add_pattern(x3, 0.240);
    gp.add_pattern(x4, 0.185);

    // Optimize GP hyperparameters using RProp.
    // Evaluate LML before optimization.
    double lml_before = gp.log_likelihood();

    // Optimize GP hyperparameters using RProp.
    libgp::RProp optimizer;
    optimizer.init();
    optimizer.maximize(&gp, 100, false);

    // Evaluate LML after optimization.
    double lml_after = gp.log_likelihood();

    std::cout << "Initial LML: " << lml_before << '\n';
    std::cout << "Optimized LML: " << lml_after << '\n';
    std::cout << "LML improvement: "
            << lml_after - lml_before << '\n';

    // Retrieve optimized hyperparameters.
    Eigen::VectorXd optimized = gp.covf().get_loghyper();

    std::cout << "Optimized length scale: "
            << std::exp(optimized(0)) << '\n';

    std::cout << "Optimized signal std: "
            << std::exp(optimized(1)) << '\n';

    std::cout << "Optimized noise std: "
            << std::exp(optimized(2)) << '\n';
            

    // Candidate solution.
    double x[] = {0.312, 0.627, 0.078};

    double mean = gp.f(x);
    double variance = gp.var(x);

    std::cout << "Training samples: 4\n";
    std::cout << "Predicted makespan (ms): " << mean << '\n';
    std::cout << "Variance: " << variance << '\n';
    std::cout << "Std. deviation: " << std::sqrt(variance) << '\n';

    return 0;
}
