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

.PHONY: all test clean

all: $(LIBRARY)

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/Gann.o: Gann.cpp Gann.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(BUILD_DIR)/GannGenetics.o: GannGenetics.cpp GannGenetics.hpp Gann.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(BUILD_DIR)/GannPopulation.o: GannPopulation.cpp GannPopulation.hpp Gann.hpp GannGenetics.hpp | $(BUILD_DIR)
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

test: $(GANN_TEST_BINARY) $(GANN_GENETICS_TEST_BINARY) $(GANN_POPULATION_TEST_BINARY)
	./$(GANN_TEST_BINARY)
	./$(GANN_GENETICS_TEST_BINARY)
	./$(GANN_POPULATION_TEST_BINARY)

clean:
	rm -rf $(BUILD_DIR)