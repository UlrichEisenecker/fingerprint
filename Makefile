# Build system for `fingerprint` — blueprint §1 mandates Make.
#
#   make            build ./build/fingerprint
#   make test       build and run the Catch2 unit tests
#   make docs       generate Doxygen HTML into doc/html
#   make clean      remove all generated artefacts

CXX      ?= clang++
CXXSTD   ?= -std=c++20
WARNINGS := -Wall -Wextra -Wpedantic

PKG_CONFIG     ?= pkg-config
OPENSSL_CFLAGS := $(shell $(PKG_CONFIG) --cflags openssl)
OPENSSL_LIBS   := $(shell $(PKG_CONFIG) --libs openssl)

# Catch2 v3 is keg-only on Homebrew, so point at the prefix explicitly.
BREW_PREFIX  ?= $(shell brew --prefix 2>/dev/null || echo /opt/homebrew)
CATCH_CFLAGS := -isystem $(BREW_PREFIX)/include
CATCH_LIBS   := -L$(BREW_PREFIX)/lib -lCatch2Main -lCatch2

CPPFLAGS += -Iinclude $(OPENSSL_CFLAGS)
CXXFLAGS += $(CXXSTD) $(WARNINGS) -O2 -g

BUILD    := build
BIN      := $(BUILD)/fingerprint
TEST_BIN := $(BUILD)/fingerprint_tests

LIB_SRCS  := src/errors.cpp src/crypto.cpp src/io.cpp src/cli.cpp
LIB_OBJS  := $(patsubst src/%.cpp,$(BUILD)/%.o,$(LIB_SRCS))
TEST_SRCS := $(wildcard tests/*.cpp)
TEST_OBJS := $(patsubst tests/%.cpp,$(BUILD)/tests/%.o,$(TEST_SRCS))

.PHONY: all test docs run clean help

all: $(BIN)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/tests:
	mkdir -p $(BUILD)/tests

$(BIN): $(BUILD)/main.o $(LIB_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(OPENSSL_LIBS)

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/tests/%.o: tests/%.cpp | $(BUILD)/tests
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CATCH_CFLAGS) -MMD -MP -c $< -o $@

$(TEST_BIN): $(TEST_OBJS) $(LIB_OBJS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(OPENSSL_LIBS) $(CATCH_LIBS)

test: $(TEST_BIN)
	$(TEST_BIN)

docs: Doxyfile
	doxygen Doxyfile

# Usage: make run FILE=path/to/file
run: $(BIN)
	./$(BIN) $(FILE)

help:
	@printf '%s\n' "targets: all | test | docs | run FILE=<path> | clean"

clean:
	rm -rf $(BUILD) doc html

-include $(wildcard $(BUILD)/*.d) $(wildcard $(BUILD)/tests/*.d)
