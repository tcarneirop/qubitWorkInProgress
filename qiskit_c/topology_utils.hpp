#ifndef TOPOLOGY_UTILS_HPP
#define TOPOLOGY_UTILS_HPP


#include <qiskit.h>
#include <string>
#include <stdexcept>
#include <vector>
#include <queue>
#include <limits>

struct PythonTarget {
    QkTarget *target;
    PyObject *owner;
};

inline std::vector<std::vector<double>> create_distance_matrix(const QkTarget* target)
{
    QkNeighbors neighbors;
    const bool all_to_all =
        qk_neighbors_from_target(target, &neighbors);

    const uint32_t N = neighbors.num_qubits;

    std::vector<std::vector<double>> Dist(
        N, std::vector<double>(
            N, std::numeric_limits<double>::infinity()
        )
    );

    if (all_to_all) {
        for (uint32_t i = 0; i < N; ++i)
            for (uint32_t j = 0; j < N; ++j)
                Dist[i][j] = (i == j) ? 0.0 : 1.0;

        qk_neighbors_clear(&neighbors);
        return Dist;
    }

    // Shortest-path distances using BFS
    for (uint32_t source = 0; source < N; ++source) {
        std::queue<uint32_t> q;

        Dist[source][source] = 0;
        q.push(source);

        while (!q.empty()) {
            uint32_t u = q.front();
            q.pop();

            for (size_t offset = neighbors.partition[u];
                 offset < neighbors.partition[u + 1];
                 ++offset) {

                uint32_t v = neighbors.neighbors[offset];

                if (Dist[source][v] ==
                    std::numeric_limits<double>::infinity()) {

                    Dist[source][v] = Dist[source][u] + 1;
                    q.push(v);
                }
            }
        }
    }

    qk_neighbors_clear(&neighbors);

    return Dist;
}

inline PythonTarget load_python_target(const std::string &topology)
{
    const std::string name = "fake_" + topology;

    PyObject *module = PyImport_ImportModule(
        "qiskit_ibm_runtime.fake_provider");

    if (!module) {
        PyErr_Print();
        throw std::runtime_error("Cannot import fake_provider");
    }

    PyObject *cls = PyObject_GetAttrString(
        module, "FakeProviderForBackendV2");

    Py_DECREF(module);

    if (!cls) {
        PyErr_Print();
        throw std::runtime_error("Cannot find backend provider");
    }

    PyObject *provider = PyObject_CallNoArgs(cls);
    Py_DECREF(cls);

    if (!provider) {
        PyErr_Print();
        throw std::runtime_error("Cannot initialize backend provider");
    }

    PyObject *backend = PyObject_CallMethod(
        provider, "backend", "s", name.c_str());

    Py_DECREF(provider);

    if (!backend) {
        PyErr_Print();
        throw std::runtime_error(
            "Cannot load topology: " + topology);
    }

    PyObject *obj = PyObject_GetAttrString(backend, "target");
    Py_DECREF(backend);

    if (!obj) {
        PyErr_Print();
        throw std::runtime_error("Cannot retrieve target");
    }

    QkTarget *borrowed = qk_target_borrow_from_python(obj);

    QkTarget *target = borrowed;

    if (!target) {
        PyErr_Print();
        throw std::runtime_error("Cannot create QkTarget");
    }

    return {target, obj};
}

#endif