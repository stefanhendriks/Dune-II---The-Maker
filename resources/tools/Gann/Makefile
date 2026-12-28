CXX ?= c++
AR ?= ar
PKG_CONFIG ?= pkg-config
CPPFLAGS ?=
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
LDFLAGS ?=
LDLIBS ?=

BUILD_DIR := build
LIBRARY := $(BUILD_DIR)/libgann.a
GANN_TEST_BINARY := $(BUILD_DIR)/gann_tests
GANN_GENETICS_TEST_BINARY := $(BUILD_DIR)/gann_genetics_tests
GANN_POPULATION_TEST_BINARY := $(BUILD_DIR)/gann_population_tests
FLAPPY_TEST_BINARY := $(BUILD_DIR)/flappy_tests
FLAPPY_DEMO_BINARY := $(BUILD_DIR)/flappy_demo
FLAPPY_SIM_BINARY := $(BUILD_DIR)/flappy_sim
FLAPPY_VALIDATE_BINARY := $(BUILD_DIR)/flappy_validate
FLAPPY_OBJECTS := $(BUILD_DIR)/World.o $(BUILD_DIR)/FlappyTraining.o $(BUILD_DIR)/GannPrint.o
SDL3_AVAILABLE := $(shell command -v $(PKG_CONFIG) >/dev/null 2>&1 && $(PKG_CONFIG) --exists sdl3 >/dev/null 2>&1 && echo yes)

ifeq ($(SDL3_AVAILABLE),yes)
ALL_DEMO_TARGETS := $(FLAPPY_DEMO_BINARY)
endif

.PHONY: all test demo clean

all: $(LIBRARY) $(FLAPPY_SIM_BINARY) $(FLAPPY_VALIDATE_BINARY) $(ALL_DEMO_TARGETS)

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/Gann.o: Gann.cpp Gann.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(BUILD_DIR)/GannGenetics.o: GannGenetics.cpp GannGenetics.hpp Gann.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(BUILD_DIR)/GannPopulation.o: GannPopulation.cpp GannPopulation.hpp Gann.hpp GannGenetics.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(BUILD_DIR)/World.o: World.cpp World.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(BUILD_DIR)/FlappyTraining.o: FlappyTraining.cpp FlappyTraining.hpp World.hpp GannPopulation.hpp GannGenetics.hpp Gann.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(BUILD_DIR)/GannPrint.o: GannPrint.cpp GannPrint.hpp Gann.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(LIBRARY): $(BUILD_DIR)/Gann.o $(BUILD_DIR)/GannGenetics.o $(BUILD_DIR)/GannPopulation.o
	$(AR) rcs $@ $^

$(GANN_TEST_BINARY): test_Gann.cpp Gann.hpp $(LIBRARY) | $(BUILD_DIR)
	@$(PKG_CONFIG) --exists 'catch2-with-main >= 3' || { echo 'Catch2 v3 and pkg-config are required for tests.' >&2; exit 1; }
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 $$($(PKG_CONFIG) --cflags catch2-with-main) $< $(LIBRARY) $(LDFLAGS) $$($(PKG_CONFIG) --libs catch2-with-main) $(LDLIBS) -o $@

$(GANN_GENETICS_TEST_BINARY): test_GannGenetics.cpp GannGenetics.hpp Gann.hpp $(LIBRARY) | $(BUILD_DIR)
	@$(PKG_CONFIG) --exists 'catch2-with-main >= 3' || { echo 'Catch2 v3 and pkg-config are required for tests.' >&2; exit 1; }
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 $$($(PKG_CONFIG) --cflags catch2-with-main) $< $(LIBRARY) $(LDFLAGS) $$($(PKG_CONFIG) --libs catch2-with-main) $(LDLIBS) -o $@

$(GANN_POPULATION_TEST_BINARY): test_GannPopulation.cpp GannPopulation.hpp Gann.hpp GannGenetics.hpp $(LIBRARY) | $(BUILD_DIR)
	@$(PKG_CONFIG) --exists 'catch2-with-main >= 3' || { echo 'Catch2 v3 and pkg-config are required for tests.' >&2; exit 1; }
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 $$($(PKG_CONFIG) --cflags catch2-with-main) $< $(LIBRARY) $(LDFLAGS) $$($(PKG_CONFIG) --libs catch2-with-main) $(LDLIBS) -o $@

$(FLAPPY_TEST_BINARY): test_flappy.cpp FlappyCsv.hpp FlappyParameters.hpp FlappyTraining.hpp World.hpp GannPrint.hpp $(FLAPPY_OBJECTS) $(LIBRARY) | $(BUILD_DIR)
	@$(PKG_CONFIG) --exists 'catch2-with-main >= 3' || { echo 'Catch2 v3 and pkg-config are required for tests.' >&2; exit 1; }
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 $$($(PKG_CONFIG) --cflags catch2-with-main) $< $(FLAPPY_OBJECTS) $(LIBRARY) $(LDFLAGS) $$($(PKG_CONFIG) --libs catch2-with-main) $(LDLIBS) -o $@

$(FLAPPY_DEMO_BINARY): flappy_demo.cpp FlappyArguments.hpp FlappyTraining.hpp World.hpp GannPrint.hpp $(FLAPPY_OBJECTS) $(LIBRARY) | $(BUILD_DIR)
	@$(PKG_CONFIG) --exists sdl3 || { echo 'SDL3 and pkg-config are required for the demo.' >&2; exit 1; }
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 $$($(PKG_CONFIG) --cflags sdl3) $< $(FLAPPY_OBJECTS) $(LIBRARY) $(LDFLAGS) $$($(PKG_CONFIG) --libs sdl3) $(LDLIBS) -o $@

$(FLAPPY_SIM_BINARY): flappy_sim.cpp FlappyArguments.hpp FlappyCsv.hpp FlappyParameters.hpp FlappyTraining.hpp World.hpp GannPrint.hpp $(FLAPPY_OBJECTS) $(LIBRARY) | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -pthread $< $(FLAPPY_OBJECTS) $(LIBRARY) $(LDFLAGS) $(LDLIBS) -o $@

$(FLAPPY_VALIDATE_BINARY): flappy_validate.cpp FlappyCsv.hpp FlappyParameters.hpp World.hpp Gann.hpp $(BUILD_DIR)/World.o $(LIBRARY) | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -pthread $< $(BUILD_DIR)/World.o $(LIBRARY) $(LDFLAGS) $(LDLIBS) -o $@

demo: $(FLAPPY_DEMO_BINARY)

test: $(GANN_TEST_BINARY) $(GANN_GENETICS_TEST_BINARY) $(GANN_POPULATION_TEST_BINARY) $(FLAPPY_TEST_BINARY)
	./$(GANN_TEST_BINARY)
	./$(GANN_GENETICS_TEST_BINARY)
	./$(GANN_POPULATION_TEST_BINARY)
	./$(FLAPPY_TEST_BINARY)

clean:
	rm -rf $(BUILD_DIR)