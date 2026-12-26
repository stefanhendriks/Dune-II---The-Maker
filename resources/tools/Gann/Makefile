CXX ?= c++
AR ?= ar
PKG_CONFIG ?= pkg-config
CPPFLAGS ?=
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
LDFLAGS ?=
LDLIBS ?=

BUILD_DIR := build
LIBRARY := $(BUILD_DIR)/libgann.a
TEST_BINARY := $(BUILD_DIR)/gann_tests

.PHONY: all test clean

all: $(LIBRARY)

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/Gann.o: Gann.cpp Gann.hpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -c $< -o $@

$(LIBRARY): $(BUILD_DIR)/Gann.o
	$(AR) rcs $@ $^

$(TEST_BINARY): test_Gann.cpp Gann.hpp $(LIBRARY) | $(BUILD_DIR)
	@$(PKG_CONFIG) --exists 'catch2-with-main >= 3' || { echo 'Catch2 v3 and pkg-config are required for tests.' >&2; exit 1; }
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 $$($(PKG_CONFIG) --cflags catch2-with-main) $< $(LIBRARY) $(LDFLAGS) $$($(PKG_CONFIG) --libs catch2-with-main) $(LDLIBS) -o $@

test: $(TEST_BINARY)
	./$(TEST_BINARY)

clean:
	rm -rf $(BUILD_DIR)