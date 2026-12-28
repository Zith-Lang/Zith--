#!/usr/bin/env python3
"""Build, validate, and time the two register-based interpreters.

Both interpreters run the same tiny program: `sum(i*i for i in 1..=N)` over
u64 registers, printing the low 64 bits. The C++ side dispatches with a
`switch`; the Zith-- side dispatches with `state`/`jump` handlers.

N is fed on stdin so the workload cannot be constant-folded away. Each
executable is checked against an independently computed checksum before it is
timed, and compilation is excluded from the measurement. Timings are
wall-clock process launches, so they include startup and scheduler noise.

Run a correctness smoke test from the repository root:

    agent-run -t 300 -c 0 -- python3 benchmarks/interpreters/run.py \
        --iterations 1000 --warmups 0 --repeats 1

Run and save a local baseline:

    agent-run -t 900 -c 0 -- python3 benchmarks/interpreters/run.py \
        --iterations 20000000 --warmups 2 --repeats 7 \
        --json-out benchmarks/interpreters/baseline.json
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import os
import platform
import shlex
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parent
MASK64 = (1 << 64) - 1
LANGUAGES = ("cpp", "zith")


class BenchmarkError(Exception):
    """An actionable benchmark setup, build, or validation failure."""


def resolve_tool(spec: str, label: str) -> list[str]:
    parts = shlex.split(spec)
    if not parts:
        raise BenchmarkError(f"{label} command is empty")
    executable = parts[0]
    path = Path(executable)
    if path.is_absolute():
        resolved = path if path.is_file() else None
    elif "/" in executable:
        candidate = Path(os.path.abspath(Path.cwd() / path))
        if not candidate.exists():
            candidate = Path(os.path.abspath(ROOT.parents[1] / path))
        resolved = candidate if candidate.is_file() else None
    else:
        found = shutil.which(executable)
        resolved = Path(found) if found else None
    if resolved is None:
        raise BenchmarkError(f"{label} not found: {executable}")
    parts[0] = os.path.abspath(str(resolved))
    return parts


def toolchain_commands(args: argparse.Namespace) -> dict[str, list[str]]:
    cpp_command = args.cxx or os.environ.get("CXX", "c++")
    if args.zithc:
        zith_command = args.zithc
    else:
        local_zithc = ROOT.parents[1] / "build" / "zithc"
        zith_command = str(local_zithc) if local_zithc.is_file() else "zithc"
    return {
        "cpp": resolve_tool(cpp_command, "C++"),
        "zith": resolve_tool(zith_command, "Zith--"),
    }


def invoke(command: list[str], cwd: Path, timeout: int = 120,
           stdin_data: str | None = None) -> subprocess.CompletedProcess[str]:
    try:
        return subprocess.run(
            command, cwd=cwd, check=False, capture_output=True, text=True,
            timeout=timeout, input=stdin_data,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise BenchmarkError(f"could not run {shlex.join(command)}: {exc}") from exc


def require_success(command: list[str], cwd: Path, language: str) -> None:
    result = invoke(command, cwd)
    if result.returncode != 0:
        detail = result.stderr.strip() or result.stdout.strip() or "(no output)"
        raise BenchmarkError(
            f"{language} build failed (exit {result.returncode}):\n{detail}"
        )


def tool_version(command: list[str], cwd: Path) -> str:
    result = invoke([*command, "--version"], cwd)
    output = (result.stdout or result.stderr).strip()
    return output.splitlines()[0] if output else "unknown"


def expected_result(iterations: int) -> int:
    # Exact sum of squares, then reduced mod 2**64. The true integer value is
    # divisible by 6, and wrapping u64 addition is congruent mod 2**64, so this
    # equals the interpreters' wrapping accumulation.
    n = iterations
    exact = n * (n + 1) * (2 * n + 1) // 6
    return exact & MASK64


def compile_programs(args: argparse.Namespace, tools: dict[str, list[str]],
                     workspace: Path) -> dict[str, Path]:
    cpp_source = ROOT / "cpp" / "interp.cpp"
    zith_source = ROOT / "zith" / "interp.zithm"
    cpp_exe = workspace / "interp-cpp"
    zith_exe = workspace / "interp-zith"

    require_success(
        [*tools["cpp"], "-std=c++17", "-O3", "-Wall", "-Wextra", "-Werror",
         str(cpp_source), "-o", str(cpp_exe)],
        workspace, "cpp")
    require_success(
        [*tools["zith"], "build", str(zith_source), "--mode", "release",
         "--opt-level", "3", "--no-cache", "-o", str(zith_exe)],
        workspace, "zith")

    for language, exe in (("cpp", cpp_exe), ("zith", zith_exe)):
        if not exe.is_file():
            raise BenchmarkError(f"{language} did not produce an executable")
    return {"cpp": cpp_exe, "zith": zith_exe}


def validate(exe: Path, language: str, iterations: int, expected: int) -> None:
    result = invoke([str(exe)], exe.parent, stdin_data=f"{iterations}\n")
    if result.returncode != 0:
        raise BenchmarkError(
            f"{language} exited {result.returncode}; stderr: "
            f"{result.stderr.strip() or '(empty)'}")
    got = result.stdout.strip()
    if got != str(expected):
        raise BenchmarkError(
            f"{language} checksum mismatch for N={iterations}: "
            f"expected {expected}, got {got!r}")


def run_once(exe: Path, language: str, iterations: int, expected: int) -> int:
    payload = f"{iterations}\n"
    start = time.perf_counter_ns()
    try:
        result = subprocess.run(
            [str(exe)], cwd=exe.parent, check=False, capture_output=True,
            text=True, timeout=120, input=payload)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise BenchmarkError(f"{language} could not run: {exc}") from exc
    elapsed_ns = time.perf_counter_ns() - start
    if result.returncode != 0:
        raise BenchmarkError(f"{language} exited {result.returncode} during timing")
    if result.stdout.strip() != str(expected):
        raise BenchmarkError(f"{language} produced a wrong checksum during timing")
    return elapsed_ns


def run_benchmarks(args: argparse.Namespace) -> dict:
    tools = toolchain_commands(args)
    versions = {lang: tool_version(tools[lang], ROOT) for lang in LANGUAGES}
    expected = expected_result(args.iterations)

    samples: dict[str, list[int]] = {lang: [] for lang in LANGUAGES}
    with tempfile.TemporaryDirectory(prefix="zith-interp-bench-") as temp:
        workspace = Path(temp)
        executables = compile_programs(args, tools, workspace)

        for language in LANGUAGES:
            validate(executables[language], language, args.iterations, expected)
            for _ in range(args.warmups):
                run_once(executables[language], language, args.iterations, expected)

        for sample_index in range(args.repeats):
            rotation = sample_index % len(LANGUAGES)
            order = LANGUAGES[rotation:] + LANGUAGES[:rotation]
            for language in order:
                samples[language].append(
                    run_once(executables[language], language, args.iterations, expected))

    results = []
    for language in LANGUAGES:
        values = samples[language]
        record = {
            "language": language,
            "samples_ns": values,
            "median_ns": int(statistics.median(values)),
            "min_ns": min(values),
        }
        results.append(record)
        print(f"{language:5} median={record['median_ns'] / 1e6:9.3f} ms "
              f"min={record['min_ns'] / 1e6:9.3f} ms checksum={expected}")

    return {
        "schema_version": 1,
        "recorded_at_utc": dt.datetime.now(dt.timezone.utc).isoformat(timespec="seconds"),
        "environment": {
            "platform": platform.platform(),
            "machine": platform.machine(),
            "cpu_count": os.cpu_count(),
        },
        "configuration": {
            "iterations": args.iterations,
            "warmups": args.warmups,
            "repeats": args.repeats,
            "timing": "wall-clock process launch; includes executable startup",
        },
        "toolchains": {
            lang: {"command": shlex.join(tools[lang]), "version": versions[lang]}
            for lang in LANGUAGES
        },
        "results": results,
    }


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--iterations", type=int, default=1_000_000)
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--repeats", type=int, default=7)
    parser.add_argument("--json-out", type=Path)
    parser.add_argument("--zithc", help="Zith-- compiler command or path")
    parser.add_argument("--cxx", help="C++ compiler command or path")
    args = parser.parse_args()
    if args.iterations <= 0:
        parser.error("--iterations must be positive")
    if args.warmups < 0:
        parser.error("--warmups cannot be negative")
    if args.repeats <= 0:
        parser.error("--repeats must be positive")
    return args


def main() -> int:
    args = parse_args()
    try:
        result = run_benchmarks(args)
        if args.json_out is not None:
            output_path = args.json_out.expanduser().resolve()
            output_path.parent.mkdir(parents=True, exist_ok=True)
            output_path.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
            print(f"wrote {output_path}")
    except BenchmarkError as exc:
        print(f"benchmark error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
