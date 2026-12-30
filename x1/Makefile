# Builds the rules, the race lookup and the small bearoff table.
# RACE names the folder of the race engine. GMP names a prefix with include/ and lib/
# when the GMP and OpenSSL headers are not installed system-wide.
RACE ?= race
CC ?= gcc
CXX ?= g++
ARCH ?= -march=native
PYTHON ?= python3
FLAGS = -O3 $(ARCH) -fPIC
QUIET = -Wno-subobject-linkage
PURETD = third_party/puretd
BEAR = 7c9acc8ec6a7ab7a460c967dc5f4f847ad2cfb79ba1e73adc9a2aa4acc2a2d68
LIBS = -lgmpxx -lgmp -lcrypto
ifneq ($(GMP),)
MULTI := $(shell $(CC) -dumpmachine)
G := $(abspath $(GMP))
INC = -I$(GMP)/include -I$(GMP)/include/$(MULTI)
LIBS = $(G)/lib/$(MULTI)/libgmpxx.a $(G)/lib/$(MULTI)/libgmp.a $(G)/lib/$(MULTI)/libcrypto.a
export CPLUS_INCLUDE_PATH = $(G)/include:$(G)/include/$(MULTI)
LOCAL = LIBS="$(LIBS)"
endif

.PHONY: all light race race-full test test-light clean
all: light build/race.so
light: build/moves.so build/inputs.so build/light.so build/bear8.bin

build/light.so: native/light.cpp native/rolls.h | build
	$(CXX) -std=c++17 $(FLAGS) -shared $< -o $@

# Race engine and tables, about 447 MiB or 46.8 GiB.
race:
	$(MAKE) -C $(RACE) $(LOCAL)
race-full:
	$(MAKE) -C $(RACE) $(LOCAL) full

test-light: light
	$(PYTHON) -m unittest discover -s tests -p test_light.py -v
	cd ../x2 && $(PYTHON) -m unittest discover -s tests -p test_light.py -v

test: all
	$(PYTHON) -m unittest discover -s tests -v

build:
	mkdir -p $@
build/bg_engine.o: $(PURETD)/bg_engine.c $(PURETD)/bg_engine.h | build
	$(CC) $(FLAGS) -c $< -o $@
build/moves.so: native/moves.cpp native/bear_lookup.h build/bg_engine.o
	$(CXX) -std=c++17 $(FLAGS) -shared -fopenmp -I$(PURETD) $< build/bg_engine.o -o $@
build/inputs.so: native/inputs.cpp native/dice48.cpp native/board.cpp native/bear_lookup.h | build
	$(CXX) -std=c++17 $(FLAGS) -shared -fopenmp native/inputs.cpp native/dice48.cpp -o $@
$(RACE)/build/path_data.hpp:
	$(MAKE) -C $(RACE) build/path_data.hpp
build/causal.o: $(RACE)/build/path_data.hpp | build
	$(CXX) -std=c++17 $(FLAGS) -I$(RACE)/include -iquote $(RACE)/build $(INC) -c $(RACE)/src/causal.cpp -o $@
build/race.so: native/race_table.cpp build/causal.o
	$(CXX) -std=c++17 $(FLAGS) $(QUIET) -shared -Wl,-Bsymbolic -I$(RACE) -I$(RACE)/include -iquote $(RACE)/build -I$(PURETD) $(INC) $< build/causal.o $(LIBS) -o $@
build/bear_build: native/bear_build.cpp | build
	$(CXX) -std=c++17 -O3 $< -o $@
build/bear8.bin: build/bear_build
	$< $@.part
	echo "$(BEAR)  $@.part" | sha256sum -c -
	mv $@.part $@
clean:
	rm -rf build
