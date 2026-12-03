
CXX = mpicxx
CXXFLAGS = -O3 -std=c++17 -fopenmp \
           -I../../qiskit_c \
           -DQISKIT_PYTHON_EXTENSION \
           -I$(VIRTUAL_ENV)/lib/python3.12/site-packages/qiskit/capi/include \
           $(shell python3-config --includes)

LDFLAGS = -fopenmp $(shell python3-config --embed --ldflags)

TARGET = grasp_exe

SRCS = grasp_exe.cpp routing_core.cpp
OBJS = $(SRCS:.cpp=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) $(LDFLAGS) -o $@

grasp_exe.o: grasp_exe.cpp grasp.hpp grasp_graph.hpp routing_core.hpp \
             grasp_options.hpp grasp_report.hpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

routing_core.o: routing_core.cpp routing_core.hpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
