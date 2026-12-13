#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# Shared configure options: upstream's own CMake build, reduced to the `common` library with
# collision (vmap/mmap) support (TOOLS_BUILD=maps-only compiles Collision/ into `common`; only
# the targets named below are built). jemalloc is off (NOJEM) because it replaces malloc, which
# hides heap bugs from ASan. Build dirs are /build-*/, which upstream's .gitignore covers.
# mayhem/cmake/hook.cmake adds the Mayhem targets without editing any upstream CMake file.
CMAKE_COMMON=(
  -DBUILD_TESTING=OFF -DNOJEM=1
  -DUSE_COREPCH=OFF -DUSE_SCRIPTPCH=OFF -DWITHOUT_GIT=ON -DSCRIPTS=none -DMODULES=none
  -DWITH_WARNINGS=OFF -DCMAKE_PROJECT_INCLUDE="$SRC/mayhem/cmake/hook.cmake"
  # MySQL >= 8 client (upstream's minimum), built from pinned source by mayhem/Dockerfile.
  -DMYSQL_CONFIG="$(ls -d /opt/toolchains/deps/mysql-*/bin/mysql_config | head -1)"
)

# 1+2) Sanitized build of `common` and the harnesses (+ -standalone reproducers). The project is
#      also compiled with -fsanitize=fuzzer-no-link so libFuzzer sees coverage of the loaders.
#      UBSan's `alignment` check alone is relaxed: DBCFileLoader::AutoProduceData packs records
#      by the format string and stores char* at unaligned offsets for every format with byte
#      fields, i.e. on valid DBC files (benign on x86). ASan and the rest of UBSan stay halting.
RELAX_FLAGS="-fno-sanitize=alignment"
# mayhem/lsan_off.cc (LeakSanitizer off at build time, SPEC §6.2 item 15) is linked into every
# fuzz and -standalone binary by mayhem/cmake/targets.cmake.
cmake -S . -B build-fuzz "${CMAKE_COMMON[@]}" -DAPPS_BUILD=none -DTOOLS_BUILD=maps-only -DMAYHEM_MODE=fuzz -DMAYHEM_LSAN_OFF="$SRC/mayhem/lsan_off.cc" -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="$SANITIZER_FLAGS $RELAX_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS" \
  -DCMAKE_CXX_FLAGS="$SANITIZER_FLAGS $RELAX_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS" \
  -DCMAKE_C_FLAGS_DEBUG="-O1" -DCMAKE_CXX_FLAGS_DEBUG="-O1"
HARNESSES=(fuzz_dbc fuzz_vmap_model fuzz_vmap_tree fuzz_mmap_tile fuzz_config)
targets=()
for h in "${HARNESSES[@]}"; do targets+=("$h" "$h-standalone"); done
cmake --build build-fuzz -j"$MAYHEM_JOBS" --target "${targets[@]}"
for h in "${HARNESSES[@]}"; do
  for b in "$h" "$h-standalone"; do
    cp -f "$(find build-fuzz -type f -name "$b" -perm -u+x | head -1)" "$SRC/$b"
  done
done

# 3) Upstream's own unit_tests suite (all of src/test, run by upstream CI), normal flags,
#    separate tree. It links the `game` library, so worldserver's libraries are configured
#    (APPS_BUILD=world-only) but only the unit_tests target is built; it needs no database.
cmake -S . -B build-test "${CMAKE_COMMON[@]}" -DAPPS_BUILD=world-only -DTOOLS_BUILD=none -DMAYHEM_MODE=test -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build build-test -j"$MAYHEM_JOBS" --target unit_tests
