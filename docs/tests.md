# Tests

[![Tests](https://github.com/vigatron/vhlibrle7b/actions/workflows/test_suite.yml/badge.svg)](https://github.com/vigatron/vhlibrle7b/actions/workflows/test_suite.yml)

Test suite of **vhlibrle7b**: how to build and run it, the `test_all.py`
runner, and the CI setup.

## Coverage

The suite covers B/S/D round-trips, edge cases, negative tests, a GCC build,
and a separate ASan/UBSan job.

## Build and run via CMake

Build and run the tests from the top-level project:

```bash
cmake -S . -B build -DVHLIBRLE7B_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

When built as the top-level project, CMake defines the option
`VHLIBRLE7B_BUILD_TESTS` (default `ON`).

## Standalone test build

Alternatively, use the standalone test build:

```bash
cd tests
./build_tests.sh --clean
ctest --test-dir build --output-on-failure
```

## `test_all.py`

`test_all.py` is the main test entry point. It configures and builds the test
executables when needed, runs all B/S/D pack/unpack pairs, compares restored
files with the originals, and runs the edge and negative tests.

```bash
# Auto-build (only when executables are missing) and run the suite.
python3 tests/test_all.py

# Force a clean rebuild, print passing output, and write a JUnit report.
python3 tests/test_all.py --clean --build --verbose --junit-xml report.xml

# Run against an existing build tree without invoking CMake.
python3 tests/test_all.py --build-dir build/tests --no-build
```

Useful options:

| Option | Description |
|--------|-------------|
| `--build` / `--no-build` | Always build / never build (default: build only if needed) |
| `--clean` | Remove the build directory before building |
| `--build-dir DIR` | Test executable directory (default: `tests/build` or `build/tests`) |
| `--original-dir DIR` | Input corpus (default: `tests/original`) |
| `--packed-dir DIR`, `--restored-dir DIR` | Output directories (cleaned before each run) |
| `--keep-outputs` | Do not clean `packed/` and `restored/` before the run |
| `--skip-packed` | Reuse existing packed files, do not re-pack |
| `--timeout SECONDS` | Per-command timeout (default: 300) |
| `--junit-xml FILE` | Write a JUnit XML report for CI |
| `--verbose` | Print output of passing checks as well |

The exit code is `0` only when every executed check passed. Missing test
executables, build failures, pack/unpack errors, and byte mismatches all
produce a non-zero exit code, so the runner can be used directly as a CI step.

## CI

CI builds the project with GCC and runs a separate ASan/UBSan job; both jobs
execute the suite through CTest, and the GCC job uploads the JUnit report as an
artifact.

See [`api.md`](api.md) for API details.