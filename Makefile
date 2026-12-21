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

# The suite's shared core (spec §2): a static library with no main, linked by every tool that comes
# next. It lives in src/core/ and its tests in tests/fdf/, so neither the wildcard above nor `fp`'s
# explicit LIB_SRCS can sweep them into the released CLI's build by accident.
#
# The object paths come from the *same* patsubst as the top-level sources, so the existing
# `$(BUILD)/%.o: src/%.cpp` rule serves them unchanged — a second, more specific pattern rule for
# src/core/ would have made the choice of rule ambiguous instead of obvious.
CORE_LIB     := $(BUILD)/libfdfcore.a
CORE_SRCS    := $(wildcard src/core/*.cpp)
CORE_OBJS    := $(patsubst src/%.cpp,$(BUILD)/%.o,$(CORE_SRCS))
FDF_TEST_BIN := $(BUILD)/fdf_tests
FDF_TEST_SRCS := $(wildcard tests/fdf/*.cpp)
FDF_TEST_OBJS  := $(patsubst tests/%.cpp,$(BUILD)/tests/%.o,$(FDF_TEST_SRCS))

# The first suite tool (spec §2). It links the core and nothing of `fp`'s: the two CLIs share the
# library and must not share objects, or a change to one would be untestable against the other.
FDF_DUPES      := $(BUILD)/fdf-dupes
FDF_DUPES_SRCS := $(wildcard src/fdf_dupes/*.cpp)
FDF_DUPES_OBJS := $(patsubst src/%.cpp,$(BUILD)/%.o,$(FDF_DUPES_SRCS))

# The second suite tool (§2): two roots, and the classes that touch both.
FDF_SHARED      := $(BUILD)/fdf-shared
FDF_SHARED_SRCS := $(wildcard src/fdf_shared/*.cpp)
FDF_SHARED_OBJS := $(patsubst src/%.cpp,$(BUILD)/%.o,$(FDF_SHARED_SRCS))

# The third suite tool (§2): the three-way partition, for auditing a reorganisation before deletion.
FDF_DIFF      := $(BUILD)/fdf-diff
FDF_DIFF_SRCS := $(wildcard src/fdf_diff/*.cpp)
FDF_DIFF_OBJS := $(patsubst src/%.cpp,$(BUILD)/%.o,$(FDF_DIFF_SRCS))

.PHONY: all test fdf-test sanitize docs format format-check gates run clean help

all: $(BIN) $(CORE_LIB) $(FDF_DUPES) $(FDF_SHARED) $(FDF_DIFF)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/tests $(BUILD)/tests/fdf $(BUILD)/core $(BUILD)/fdf_dupes $(BUILD)/fdf_shared $(BUILD)/fdf_diff:
	mkdir -p $@

$(CORE_OBJS): | $(BUILD)/core
$(FDF_DUPES_OBJS): | $(BUILD)/fdf_dupes
$(FDF_SHARED_OBJS): | $(BUILD)/fdf_shared
$(FDF_DIFF_OBJS): | $(BUILD)/fdf_diff
$(FDF_TEST_OBJS): | $(BUILD)/tests/fdf

$(BIN): $(BUILD)/main.o $(LIB_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(OPENSSL_LIBS)

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/tests/%.o: tests/%.cpp | $(BUILD)/tests
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CATCH_CFLAGS) -MMD -MP -c $< -o $@

$(TEST_BIN): $(TEST_OBJS) $(LIB_OBJS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(OPENSSL_LIBS) $(CATCH_LIBS)

# `rm -f` first: `ar rcs` updates an existing archive in place, which would leave objects from an
# earlier build behind and produce a library that no longer matches the sources.
$(CORE_LIB): $(CORE_OBJS)
	rm -f $@
	ar rcs $@ $^

$(FDF_DUPES): $(FDF_DUPES_OBJS) $(CORE_LIB) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(FDF_DUPES_OBJS) $(CORE_LIB) -o $@ $(OPENSSL_LIBS)

$(FDF_SHARED): $(FDF_SHARED_OBJS) $(CORE_LIB) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(FDF_SHARED_OBJS) $(CORE_LIB) -o $@ $(OPENSSL_LIBS)

$(FDF_DIFF): $(FDF_DIFF_OBJS) $(CORE_LIB) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(FDF_DIFF_OBJS) $(CORE_LIB) -o $@ $(OPENSSL_LIBS)

# The suite's tests link the core but not `fp`'s objects: the core must stand on its own, or a
# refactor that changes the CLI cannot be shown to have left it alone.
$(FDF_TEST_BIN): $(FDF_TEST_OBJS) $(CORE_LIB)
	$(CXX) $(CXXFLAGS) $(FDF_TEST_OBJS) $(CORE_LIB) -o $@ $(OPENSSL_LIBS) $(CATCH_LIBS)

# `test` builds the product under test as well: the integration tests drive
# ./build/fp as a subprocess, so on a clean tree `make test` alone must not fail
# merely because the executable was never linked.
# `$(FDF_DUPES)` belongs here for the same reason `$(BIN)` does: the suite's CLI tests run the tool as
# a subprocess, so on a clean tree `make test` alone must not fail merely because the tool was never
# linked. Found the same way — after `make clean`, `make test` failed on a missing binary.
test: $(TEST_BIN) $(BIN) $(FDF_TEST_BIN) $(FDF_DUPES) $(FDF_SHARED) $(FDF_DIFF)
	$(TEST_BIN)
	$(FDF_TEST_BIN)

# The suite has no CLI yet (spec §13, M1), so its only runnable target is the test binary.
fdf-test: $(FDF_TEST_BIN)
	$(FDF_TEST_BIN)

# A build with the sanitizers on, for the cases where "it did not crash" is not evidence. Kept out of
# `make test` because it is a second, slower build of every object rather than an extra check on the
# first. Its reason for existing is recorded: a report that borrowed from a walk which had already
# died rendered a garbage size and an empty path instead of failing, and only a sanitizer named the
# line. Run it when a failure smells like memory rather than logic.
SANITIZE_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -O1
SANITIZE_BUILD := $(BUILD)-sanitize
JOBS           := $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)

sanitize:
	$(MAKE) clean
	$(MAKE) -j$(JOBS) CXX=clang++ BUILD=$(SANITIZE_BUILD) \
	  EXTRA_CXXFLAGS="$(SANITIZE_FLAGS)" \
	  $(SANITIZE_BUILD)/fp $(SANITIZE_BUILD)/fp_tests $(SANITIZE_BUILD)/fdf_tests \
	  $(SANITIZE_BUILD)/fdf-dupes $(SANITIZE_BUILD)/fdf-shared $(SANITIZE_BUILD)/fdf-diff
	@# `fp`'s integration tests drive the executable as a subprocess, so they have to be told where
	@# this build put it; the fixture already reads FINGERPRINT_BIN for exactly that.
	FINGERPRINT_BIN=$(SANITIZE_BUILD)/fp $(SANITIZE_BUILD)/fp_tests
	FDF_DUPES_BIN=$(SANITIZE_BUILD)/fdf-dupes 	FDF_SHARED_BIN=$(SANITIZE_BUILD)/fdf-shared \
	FDF_DIFF_BIN=$(SANITIZE_BUILD)/fdf-diff $(SANITIZE_BUILD)/fdf_tests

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
# Version matters, so both targets print it — same reason `docs` prints Doxygen's version. Verified on
# clang-format 23.1.5; since 2026-12-21 this tracks the current Homebrew clang-format (23.1.8) by owner
# decision — keep up with the tools, no downgrades — and the tree was reformatted with it in a dedicated
# commit. One visible layout change came with the upgrade: struct members carrying trailing `///<`
# comments indent deeper than the plain 3-space step. ubuntu-24.04 runners ship only 16.0.6/17.0.6/18.1.3
# and macos-15 ships neither, so `format-check` is deliberately NOT wired into CI until the version is
# pinned like DOXYGEN_PIN — otherwise CI and local would disagree about what "formatted" means (finding
# F7 again).
FORMAT_SRCS := $(shell git ls-files '*.cpp' '*.hpp')

format:
	@echo "format: clang-format $$(clang-format --version | head -1)"
	clang-format --style=file -i $(FORMAT_SRCS)

format-check:
	@echo "format-check: clang-format $$(clang-format --version | head -1)"
	clang-format --dry-run --Werror --style=file $(FORMAT_SRCS)

# The Definition of Done as one command: scripts/gates.sh encodes the sequence AND its two
# traps (clean between toolchains; the libstdc++ gate compiles but does not link the test
# binaries). Reading it here would restate the script — the script is the single source.
gates:
	./scripts/gates.sh

# Usage: make run FILE=path/to/file
run: $(BIN)
	./$(BIN) $(FILE)

help:
	@printf '%s\n' "targets: all | test | docs | format | format-check | gates | run FILE=<path> | clean"

clean:
	rm -rf $(BUILD) $(BUILD)-sanitize doc html

# Every generated dependency file, in every subdirectory. The two wildcards this replaced covered
# build/ and build/tests/ only, so the suite's own directories — build/core/ and build/tests/fdf/ —
# had their .d files generated and then ignored: a header change triggered no rebuild, and a stale
# object produced a test run against code that no longer existed. Found 2026-12-15 that way.
# `find` rather than a longer list of wildcards, so the next subdirectory does not repeat the mistake.
-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)
