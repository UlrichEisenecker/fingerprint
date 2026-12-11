# Build system for `fingerprint` — blueprint §1 mandates Make.
#
#   make            build ./build/fp
#   make test       build and run the Catch2 unit tests
#   make docs       generate Doxygen HTML into doc/html
#   make clean      remove all generated artefacts

# Language level: C++23 (blueprint §1 "migration path to C++23" — completed for the
# toolchain and library features that are available on both libstdc++ >= 13 and libc++;
# see README "C++23 status" for what is deliberately deferred).
CXX      ?= clang++
CXXSTD   ?= -std=c++23
WARNINGS := -Wall -Wextra -Wpedantic
# Set by CI to promote warnings into errors: make EXTRA_CXXFLAGS=-Werror
EXTRA_CXXFLAGS ?=

PKG_CONFIG     ?= pkg-config
OPENSSL_CFLAGS := $(shell $(PKG_CONFIG) --cflags openssl)
OPENSSL_LIBS   := $(shell $(PKG_CONFIG) --libs openssl)


# Catch2 v3: prefer pkg-config (Linux distro packages), fall back to Homebrew's
# keg-only prefix on macOS.
CATCH_VIA_PKGCONFIG := $(shell $(PKG_CONFIG) --exists catch2-with-main 2>/dev/null && echo yes)
ifeq ($(CATCH_VIA_PKGCONFIG),yes)
  # Rewrite -I to -isystem so Catch2's own headers (it uses __COUNTER__, which Apple
  # clang flags as a C2y extension under -Wpedantic) never pollute our build.
  CATCH_CFLAGS := $(patsubst -I%,-isystem %,$(shell $(PKG_CONFIG) --cflags catch2-with-main))
  CATCH_LIBS   := $(shell $(PKG_CONFIG) --libs catch2-with-main)
else
  # No pkg-config metadata: use Homebrew's keg-only prefix on macOS, a conventional
  # /usr/local install elsewhere (e.g. a source-built Catch2 in CI).
  BREW_PREFIX  ?= $(shell brew --prefix 2>/dev/null || echo /usr/local)
  CATCH_CFLAGS := -isystem $(BREW_PREFIX)/include
  CATCH_LIBS   := -L$(BREW_PREFIX)/lib -lCatch2Main -lCatch2
endif

CPPFLAGS += -Iinclude $(OPENSSL_CFLAGS)
CXXFLAGS += $(CXXSTD) $(WARNINGS) -O2 -g $(EXTRA_CXXFLAGS)

BUILD    := build
# The executable is `fp` — short enough to type all day (owner decision D13, 2026-12-10). The project,
# the namespace and the include directory stay `fingerprint`; only the binary name changed.
BIN      := $(BUILD)/fp
TEST_BIN := $(BUILD)/fp_tests

LIB_SRCS  := src/errors.cpp src/crypto.cpp src/io.cpp src/cli.cpp
LIB_OBJS  := $(patsubst src/%.cpp,$(BUILD)/%.o,$(LIB_SRCS))
TEST_SRCS := $(wildcard tests/*.cpp)
TEST_OBJS := $(patsubst tests/%.cpp,$(BUILD)/tests/%.o,$(TEST_SRCS))

.PHONY: all test docs format format-check run clean help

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

# `test` builds the product under test as well: the integration tests drive
# ./build/fp as a subprocess, so on a clean tree `make test` alone must not fail
# merely because the executable was never linked.
test: $(TEST_BIN) $(BIN)
	$(TEST_BIN)

# docs/HISTORY.md is excluded from the doc set in Doxyfile: it is a verbatim transcript whose
# C++ fragments older Doxygen releases misparse, and README/AGENTS therefore link to it by GitHub URL
# rather than relative path — a relative link to an excluded file becomes an unresolvable \ref.
#
# The docs gate is only as strict as the Doxygen running it (WARN_AS_ERROR), so CI pins 1.18.0 on Linux
# via scripts/setup-dev.sh instead of accepting apt's 1.9.8, whose Markdown parser rejects constructs
# this repo uses — see docs/CPP23-COMPATIBILITY.md finding F7. The version is printed below so every
# log says which parser was in charge.
docs: Doxyfile
	@echo "docs: doxygen $$(doxygen --version 2>/dev/null | head -1) — gate verified on 1.18 (F7)"
	doxygen Doxyfile

# Formatting follows FORMATTING_GUIDELINES.md §11.3; .clang-format is the single source of truth.
#
# Version matters, so both targets print it — same reason `docs` prints Doxygen's version. This profile
# was verified on clang-format 23.1.5; ubuntu-24.04 runners ship only 16.0.6/17.0.6/18.1.3 and macos-15
# ships neither, so `format-check` is deliberately NOT wired into CI until the version is pinned like
# DOXYGEN_PIN — otherwise CI and local would disagree about what "formatted" means (finding F7 again).
FORMAT_SRCS := $(shell git ls-files '*.cpp' '*.hpp')

format:
	@echo "format: clang-format $$(clang-format --version | head -1)"
	clang-format --style=file -i $(FORMAT_SRCS)

format-check:
	@echo "format-check: clang-format $$(clang-format --version | head -1)"
	clang-format --dry-run --Werror --style=file $(FORMAT_SRCS)

# Usage: make run FILE=path/to/file
run: $(BIN)
	./$(BIN) $(FILE)

help:
	@printf '%s\n' "targets: all | test | docs | format | format-check | run FILE=<path> | clean"

clean:
	rm -rf $(BUILD) doc html

-include $(wildcard $(BUILD)/*.d) $(wildcard $(BUILD)/tests/*.d)
