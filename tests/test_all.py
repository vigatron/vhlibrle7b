#!/usr/bin/env python3
"""Comprehensive test runner for vhlibrle7b (B-Mode, S-Mode, D-Mode).

The runner can configure and build the test executables (unless --no-build),
runs the edge and pack/unpack round-trip tests, compares restored files with
the originals, optionally writes a JUnit XML report, and returns a non-zero
exit code if anything fails.

Typical usage:
    python3 tests/test_all.py                     # auto-build + run
    python3 tests/test_all.py --build             # force a rebuild
    python3 tests/test_all.py --no-build --verbose
    python3 tests/test_all.py --junit-xml report.xml
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from pathlib import Path


# Executables that must be present before the suite may run.
TEST_EXECUTABLES = (
    "test_pack_bmode",
    "test_unpack_bmode",
    "test_pack_smode",
    "test_unpack_smode",
    "test_pack_dmode",
    "test_unpack_dmode",
    "test_dmode_edge",
    "test_smode_edge",
    "test_header_validation",
    "test_unpack_dmode_advanced",
)

# Executables that take no command-line arguments.
EDGE_TESTS = (
    ("D-Mode edge tests", "test_dmode_edge"),
    ("S-Mode edge tests", "test_smode_edge"),
    ("Header validation tests", "test_header_validation"),
)


def executable_name(name: str) -> str:
    """Return the platform-specific executable file name."""
    return name + (".exe" if os.name == "nt" else "")


def executable_path(build_dir: Path, name: str) -> Path:
    """Return the full path of a test executable inside the build directory."""
    return build_dir / executable_name(name)


def read_project_version(project_root: Path) -> str:
    """Read the project version from the top-level CMakeLists.txt."""
    try:
        text = (project_root / "CMakeLists.txt").read_text(encoding="utf-8")
    except OSError:
        return "unknown"
    match = re.search(
        r"project\s*\(\s*vhlibrle7b\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)",
        text,
        re.IGNORECASE,
    )
    return match.group(1) if match else "unknown"


def missing_executables(build_dir: Path) -> list[str]:
    """Return the names of required test executables that are missing."""
    return [
        name
        for name in TEST_EXECUTABLES
        if not executable_path(build_dir, name).is_file()
    ]


def reset_output_dir(path: Path) -> None:
    """Remove every entry inside an output directory, keeping the directory."""
    if not path.is_dir():
        return
    for entry in path.iterdir():
        if entry.is_dir() and not entry.is_symlink():
            shutil.rmtree(entry)
        else:
            entry.unlink()


@dataclass
class CheckResult:
    """Result of a single test-suite check."""

    name: str
    status: str  # "passed", "failed" or "skipped"
    duration: float
    message: str = ""


class TestRunner:
    """Run all vhlibrle7b tests and report a summary."""

    def __init__(
        self,
        build_dir: Path,
        original_dir: Path,
        packed_dir: Path,
        restored_dir: Path,
        tests_dir: Path,
        project_root: Path,
        verbose: bool = False,
        skip_packed: bool = False,
        timeout: float = 300.0,
    ) -> None:
        self.build_dir = build_dir.resolve()
        self.original_dir = original_dir.resolve()
        self.packed_dir = packed_dir.resolve()
        self.restored_dir = restored_dir.resolve()
        self.tests_dir = tests_dir.resolve()
        self.project_root = project_root.resolve()
        self.verbose = verbose
        self.skip_packed = skip_packed
        self.timeout = timeout
        self.passed = 0
        self.failed = 0
        self.skipped = 0
        self.failures: list[str] = []
        self.results: list[CheckResult] = []

    def log(self, message: str) -> None:
        print(message, flush=True)

    def record(
        self, name: str, status: str, duration: float, message: str = ""
    ) -> None:
        """Store one check result and update the counters."""
        if status == "passed":
            self.passed += 1
        elif status == "failed":
            self.failed += 1
            self.failures.append(name)
        else:
            self.skipped += 1
        self.results.append(CheckResult(name, status, duration, message))

    def skip(self, name: str, reason: str) -> None:
        """Record a deliberately skipped check."""
        self.log(f"[SKIP] {name}: {reason}")
        self.record(name, "skipped", 0.0, reason)

    def run(self, name: str, command: list[str]) -> bool:
        """Run one test command and record the result."""
        start = time.monotonic()
        try:
            result = subprocess.run(
                command,
                cwd=self.build_dir,
                capture_output=True,
                text=True,
                timeout=self.timeout,
                check=False,
            )
        except FileNotFoundError:
            self.record(name, "failed", time.monotonic() - start, "not found")
            self.log(f"[FAIL] {name}: executable not found: {command[0]}")
            return False
        except subprocess.TimeoutExpired:
            self.record(name, "failed", time.monotonic() - start, "timeout")
            self.log(f"[FAIL] {name}: timed out after {self.timeout:g} seconds")
            return False

        duration = time.monotonic() - start
        if result.returncode != 0:
            self.record(
                name, "failed", duration, f"exit code {result.returncode}"
            )
            self.log(f"[FAIL] {name} (exit {result.returncode})")
            if result.stdout.strip():
                self.log(result.stdout.rstrip())
            if result.stderr.strip():
                self.log(result.stderr.rstrip())
            return False

        self.record(name, "passed", duration)
        if self.verbose:
            self.log(f"[PASS] {name}")
            if result.stdout.strip():
                self.log(result.stdout.rstrip())
        return True

    def compare_files(self, name: str, expected: Path, actual: Path) -> bool:
        """Compare two files byte-by-byte."""
        start = time.monotonic()
        try:
            expected_data = expected.read_bytes()
            actual_data = actual.read_bytes()
        except OSError as exc:
            self.record(name, "failed", time.monotonic() - start, str(exc))
            self.log(f"[FAIL] {name}: cannot read file: {exc}")
            return False

        if expected_data != actual_data:
            self.record(
                name, "failed", time.monotonic() - start, "data differs"
            )
            self.log(f"[FAIL] {name}: restored data differs from the original")
            return False

        self.record(name, "passed", time.monotonic() - start)
        if self.verbose:
            self.log(f"[PASS] {name}")
        return True

    def build_tests(self) -> bool:
        """Configure and build the tests, reusing the existing build tree."""
        build_dir = self.build_dir
        parent_cache = (build_dir.parent / "CMakeCache.txt").is_file()
        nested = build_dir.name == "tests" and parent_cache

        if nested:
            # build/tests is part of a top-level project build.
            source_dir = self.project_root
            build_root = build_dir.parent
        else:
            source_dir = self.tests_dir
            build_root = build_dir

        configure = [
            "cmake",
            "-S",
            str(source_dir),
            "-B",
            str(build_root),
            "-DVHLIBRLE7B_BUILD_TESTS=ON",
        ]
        if not (build_root / "CMakeCache.txt").is_file():
            configure.append("-DCMAKE_BUILD_TYPE=Debug")
        self.log("[BUILD] " + " ".join(configure))
        if not self._run_build_command(configure, "configure"):
            return False

        build = ["cmake", "--build", str(build_root), "--parallel"]
        self.log("[BUILD] " + " ".join(build))
        return self._run_build_command(build, "build")

    def _run_build_command(self, command: list[str], stage: str) -> bool:
        """Run one build-system command and report failures."""
        try:
            result = subprocess.run(command, check=False)
        except FileNotFoundError:
            self.log(f"[BUILD] {stage} failed: cmake executable not found")
            return False
        if result.returncode != 0:
            self.log(f"[BUILD] {stage} failed with exit code {result.returncode}")
            return False
        return True

    def clean_build_dir(self) -> bool:
        """Remove the build directory before a forced rebuild."""
        if not self.build_dir.exists():
            return True
        self.log(f"[BUILD] removing {self.build_dir}")
        try:
            shutil.rmtree(self.build_dir)
        except OSError as exc:
            self.log(f"[BUILD] cannot remove {self.build_dir}: {exc}")
            return False
        return True

    def test_edges(self) -> None:
        """Run no-argument edge and validation tests."""
        for name, executable in EDGE_TESTS:
            self.run(name, [str(executable_path(self.build_dir, executable))])

    def test_files(self) -> None:
        """Run B/S/D pack-unpack tests for every input file."""
        files = sorted(
            p
            for p in self.original_dir.iterdir()
            if p.is_file() and not p.name.startswith(".")
        )
        if not files:
            self.log(f"[FAIL] no input files in {self.original_dir}")
            self.record("input files", "failed", 0.0, "no input files")
            return

        for source in files:
            base = source.name
            self.log(f"Testing: {base}")

            packed_b = self.packed_dir / f"{base}.bmode"
            self._roundtrip(
                source,
                base,
                "B-Mode",
                "test_pack_bmode",
                [source, packed_b],
                "test_unpack_bmode",
                [packed_b],
                self.restored_dir / f"{base}.bmode.restored",
                [packed_b],
            )

            packed_s = self.packed_dir / f"{base}.smode"
            self._roundtrip(
                source,
                base,
                "S-Mode",
                "test_pack_smode",
                [source, packed_s],
                "test_unpack_smode",
                [packed_s],
                self.restored_dir / f"{base}.smode.restored",
                [packed_s],
            )

            ctrl = self.packed_dir / f"{base}.dmode.ctrl"
            data = self.packed_dir / f"{base}.dmode.data"
            self._roundtrip(
                source,
                base,
                "D-Mode",
                "test_pack_dmode",
                [source, ctrl, data],
                "test_unpack_dmode",
                [ctrl, data],
                self.restored_dir / f"{base}.dmode.restored",
                [ctrl, data],
            )

            # Supplementary advanced D-Mode check (CRC only).
            if ctrl.is_file() and data.is_file():
                self.run(
                    f"D-Mode advanced: {base}",
                    [
                        str(
                            executable_path(
                                self.build_dir, "test_unpack_dmode_advanced"
                            )
                        ),
                        str(ctrl),
                        str(data),
                    ],
                )

    def _roundtrip(
        self,
        source: Path,
        base: str,
        mode: str,
        pack_executable: str,
        pack_args: list[Path],
        unpack_executable: str,
        unpack_args: list[Path],
        restored: Path,
        packed_outputs: list[Path],
    ) -> None:
        """Run pack, unpack and compare checks for one mode and one file."""
        pack_name = f"{mode} pack: {base}"
        if self.skip_packed and all(p.is_file() for p in packed_outputs):
            self.skip(pack_name, "reusing existing packed file")
        elif not self.run(
            pack_name,
            [
                str(executable_path(self.build_dir, pack_executable)),
                *(str(arg) for arg in pack_args),
            ],
        ):
            # The pack step failed: skip unpack/compare for this mode only.
            return

        if self.run(
            f"{mode} unpack: {base}",
            [
                str(executable_path(self.build_dir, unpack_executable)),
                *(str(arg) for arg in unpack_args),
                str(restored),
            ],
        ):
            self.compare_files(f"{mode} compare: {base}", source, restored)

    def summary(self) -> int:
        """Print the summary and return the process exit code."""
        total = self.passed + self.failed + self.skipped
        self.log("")
        self.log("=" * 60)
        self.log("TEST SUMMARY")
        self.log("=" * 60)
        self.log(f"Passed:  {self.passed}")
        self.log(f"Failed:  {self.failed}")
        self.log(f"Skipped: {self.skipped}")
        self.log(f"Total:   {total}")
        if self.failures:
            self.log("")
            self.log("Failed tests:")
            for failure in self.failures:
                self.log(f"  - {failure}")
        self.log("=" * 60)
        return 0 if self.failed == 0 else 1

    def write_junit_xml(self, path: Path) -> bool:
        """Write the collected results as a JUnit XML report."""
        total = self.passed + self.failed + self.skipped
        duration = sum(result.duration for result in self.results)
        suite = ET.Element(
            "testsuite",
            name="vhlibrle7b",
            tests=str(total),
            failures=str(self.failed),
            errors="0",
            skipped=str(self.skipped),
            time=f"{duration:.3f}",
        )
        for result in self.results:
            case = ET.SubElement(
                suite,
                "testcase",
                classname="vhlibrle7b",
                name=result.name,
                time=f"{result.duration:.3f}",
            )
            if result.status == "failed":
                ET.SubElement(
                    case, "failure", message=result.message or "failed"
                )
            elif result.status == "skipped":
                ET.SubElement(
                    case, "skipped", message=result.message or "skipped"
                )
        root = ET.Element("testsuites")
        root.append(suite)
        try:
            path.parent.mkdir(parents=True, exist_ok=True)
            ET.ElementTree(root).write(
                path, encoding="utf-8", xml_declaration=True
            )
        except OSError as exc:
            self.log(f"[FAIL] cannot write JUnit XML {path}: {exc}")
            return False
        self.log(f"JUnit XML report: {path}")
        return True


def default_build_dir(tests_dir: Path, project_root: Path) -> Path:
    """Pick an existing build directory, otherwise the standalone one."""
    candidates = (tests_dir / "build", project_root / "build" / "tests")
    for candidate in candidates:
        if candidate.is_dir() and not missing_executables(candidate):
            return candidate
    return tests_dir / "build"


def parse_args() -> argparse.Namespace:
    """Parse command-line arguments."""
    tests_dir = Path(__file__).resolve().parent
    project_root = tests_dir.parent

    parser = argparse.ArgumentParser(
        description="vhlibrle7b comprehensive test runner",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=(
            "Exit code is 0 only when every executed check passed.\n"
            "Build behaviour: --build forces a rebuild, --no-build never "
            "builds,\nand the default is to build only when test "
            "executables are missing."
        ),
    )
    parser.add_argument(
        "--build-dir",
        type=Path,
        default=None,
        help=(
            "directory containing the compiled test executables "
            f"(default: {tests_dir / 'build'} or build/tests when present)"
        ),
    )
    parser.add_argument(
        "--original-dir",
        type=Path,
        default=tests_dir / "original",
        help="directory containing the original test files",
    )
    parser.add_argument(
        "--packed-dir",
        type=Path,
        default=project_root / "tests" / "packed",
        help="directory for packed output files",
    )
    parser.add_argument(
        "--restored-dir",
        type=Path,
        default=project_root / "tests" / "restored",
        help="directory for restored output files",
    )
    parser.add_argument(
        "--skip-packed",
        action="store_true",
        help="reuse existing packed files when they are present",
    )
    parser.add_argument(
        "--keep-outputs",
        action="store_true",
        help="do not clean packed/restored directories before testing",
    )
    parser.add_argument(
        "--verbose",
        action="store_true",
        help="print successful test output as well",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=300.0,
        help="per-command timeout in seconds (default: 300)",
    )
    parser.add_argument(
        "--junit-xml",
        type=Path,
        default=None,
        help="write a JUnit XML report to this path",
    )
    build_group = parser.add_mutually_exclusive_group()
    build_group.add_argument(
        "--build",
        action="store_true",
        help="always configure and build the tests before running them",
    )
    build_group.add_argument(
        "--no-build",
        action="store_true",
        help="never build; fail if the test executables are missing",
    )
    parser.add_argument(
        "--clean",
        action="store_true",
        help="remove the build directory before building (requires a build)",
    )
    return parser.parse_args()


def main() -> int:
    """Program entry point."""
    args = parse_args()

    tests_dir = Path(__file__).resolve().parent
    project_root = tests_dir.parent
    build_dir = (
        args.build_dir
        if args.build_dir is not None
        else default_build_dir(tests_dir, project_root)
    )
    version = read_project_version(project_root)

    if not args.original_dir.is_dir():
        print(f"Original directory does not exist: {args.original_dir}")
        return 1
    if args.clean and args.no_build:
        print("--clean cannot be combined with --no-build")
        return 1

    runner = TestRunner(
        build_dir=build_dir,
        original_dir=args.original_dir,
        packed_dir=args.packed_dir,
        restored_dir=args.restored_dir,
        tests_dir=tests_dir,
        project_root=project_root,
        verbose=args.verbose,
        skip_packed=args.skip_packed,
        timeout=args.timeout,
    )

    start = time.monotonic()
    missing = missing_executables(runner.build_dir)
    should_build = not args.no_build and (
        args.build
        or args.clean
        or bool(missing)
        or not runner.build_dir.is_dir()
    )

    if should_build:
        if args.clean and not runner.clean_build_dir():
            return 1
        if not runner.build_tests():
            print("Test build failed.")
            return 1
        missing = missing_executables(runner.build_dir)

    if missing:
        print(
            "Missing test executables in "
            f"{runner.build_dir}: {', '.join(missing)}"
        )
        print("Build the tests first or run without --no-build.")
        return 1

    if not args.keep_outputs:
        if not args.skip_packed:
            reset_output_dir(runner.packed_dir)
        reset_output_dir(runner.restored_dir)

    runner.packed_dir.mkdir(parents=True, exist_ok=True)
    runner.restored_dir.mkdir(parents=True, exist_ok=True)

    print("=" * 60)
    print(f"vhlibrle7b Test Suite v{version}")
    print("Modes: B-Mode, S-Mode, D-Mode")
    print(f"Build directory: {runner.build_dir}")
    print("=" * 60)

    runner.test_edges()
    runner.test_files()
    exit_code = runner.summary()

    if args.junit_xml is not None and not runner.write_junit_xml(
        args.junit_xml
    ):
        exit_code = 1
    if args.verbose:
        print(f"Elapsed: {time.monotonic() - start:.2f} s")
    return exit_code


if __name__ == "__main__":
    sys.exit(main())