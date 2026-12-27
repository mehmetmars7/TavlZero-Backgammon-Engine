CXX ?= g++
CXXFLAGS ?= -std=c++17 -O3 -march=native
CPPFLAGS += -Iinclude -iquote build
LIBS ?= -lgmpxx -lgmp -lcrypto
OMP ?= -fopenmp
PYTHON ?= python3
.PHONY: all small full builders
all: build/race small build/profiles
	$(PYTHON) tools/generate.py --compact
small: data/three.rac data/six.prt
builders: build/profiles build/abstract build/packets build/sweep
full: build/race small builders
	$(PYTHON) tools/generate.py
build data:
	mkdir -p $@
build/path_data.hpp: scripts/pathpack.py $(wildcard proof-data/*/*) | build
	$(PYTHON) -B $< $@.part
	mv $@.part $@
build/causal.o: build/path_data.hpp
build/%.o: src/%.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
build/race: build/cli.o build/solver.o build/json.o build/causal.o
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LIBS)
build/%: tablebases/%.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(OMP) -MMD -MP $< -o $@ $(LIBS)
build/three: tools/three/race.cpp tools/three/board.hpp tools/three/exact.hpp | build
	$(CXX) $(CXXFLAGS) -DEXPONENT=25 $< -o $@
build/six: tools/six/home_solver.cpp tools/six/exact.hpp | build
	$(CXX) $(CXXFLAGS) $(OMP) -DEXACT $< -o $@
data/three.rac: build/three | data
	$< --sweep 3 23 $@.part >build/three.log
	echo "d8f9ec525f8215ceb68d5685311c7076c124655b0cdb0d90117d1174faf223e6  $@.part" | sha256sum -c -
	mv $@.part $@
data/six.prt: build/six | data
	$< --sweep 6 --table $@.part >build/six.log
	echo "83a70422d29a223f974d7bfe5e8f2782a3f6c22ae150a29646e65a23dd799a51  $@.part" | sha256sum -c -
	mv $@.part $@
-include $(wildcard build/*.d)

