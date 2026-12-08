CXX = g++
CXXFLAGS = -O3 -std=c++17 -Wall -Wextra

LIBGP_DIR = external/libgp

INCLUDES = -I$(LIBGP_DIR)/include \
           -I$(LIBGP_DIR)/build/include \
           -I/usr/include/eigen3

LIBS = $(LIBGP_DIR)/build/libgp.a

sanity_gp: sanity_gp.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(LIBS) -o $@

heuristics-topology:
	$(CXX) $(CXXFLAGS) -DQISKIT_PYTHON_EXTENSION \
		$(INCLUDES) \
		-I$(VIRTUAL_ENV)/lib/python3.12/site-packages/qiskit/capi/include \
		$(shell python3-config --includes) \
		heuristics/heuristics_topology.cpp \
		-o heuristics_topology.exe \
		$(LIBS) \
		$(shell python3-config --embed --ldflags)

clean:
	rm -f sanity_gp heuristics_topology.exe

.PHONY: clean heuristics-topology