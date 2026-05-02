#!/usr/bin/env python3
"""
scripts/benchmark.py
====================
Standalone benchmarker — runs seq and MPI binaries, writes timings.csv.
Can be used directly without run_tests.sh:

    python3 scripts/benchmark.py [--runs N] [--procs 1,2,4,8]

Times are extracted from the programs' own stdout ("X.XXXXXX seconds"),
falling back to wall-clock if nothing matches (e.g. if you change the
printf format).
"""

import argparse
import csv
import os
import re
import subprocess
import sys
import time
from pathlib import Path
from statistics import median

# ---------------------------------------------------------------------------
# Configuration defaults
# ---------------------------------------------------------------------------
DEFAULT_RUNS  = 3
DEFAULT_PROCS = [1, 2, 4, 6]
SEQ_BIN       = "bin/seq"
MPI_BIN       = "bin/mpi"
RESULTS_DIR   = Path("results")
TIMINGS_CSV   = RESULTS_DIR / "timings.csv"

# Regex that matches lines like:
#   Sequential render time: 12.345678 seconds
#   MPI render time: 3.210000 seconds (4 ranks)
TIME_RE = re.compile(r"(\d+\.\d+)\s+seconds")


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
def run_once(cmd: list[str]) -> float:
    """Run *cmd*, return the render time reported in stdout (or wall-clock)."""
    wall_start = time.perf_counter()
    result = subprocess.run(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    wall_elapsed = time.perf_counter() - wall_start

    if result.returncode != 0:
        print(f"  [WARN] non-zero exit ({result.returncode}): {' '.join(cmd)}")
        print(result.stdout[-400:])

    match = TIME_RE.search(result.stdout)
    if match:
        return float(match.group(1))

    print(f"  [WARN] no time found in output — using wall-clock ({wall_elapsed:.3f}s)")
    return wall_elapsed


def benchmark(label: str, cmd: list[str], runs: int) -> float:
    """Run *cmd* `runs` times, return the median time."""
    times = []
    for i in range(1, runs + 1):
        t = run_once(cmd)
        times.append(t)
        print(f"    run {i}/{runs}  →  {t:.3f}s")
    med = median(times)
    print(f"  ✓  {label}  median = {med:.3f}s")
    return med


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------
def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Ray-tracer benchmarker")
    p.add_argument("--runs",  type=int, default=DEFAULT_RUNS,
                   help=f"Repetitions per config (default {DEFAULT_RUNS})")
    p.add_argument("--procs", type=str,
                   default=",".join(map(str, DEFAULT_PROCS)),
                   help="Comma-separated -np values (default 1,2,4,6)")
    p.add_argument("--seq-only",  action="store_true", help="Skip MPI runs")
    p.add_argument("--mpi-only",  action="store_true", help="Skip sequential run")
    p.add_argument("--out", type=Path, default=TIMINGS_CSV,
                   help=f"Output CSV path (default {TIMINGS_CSV})")
    return p.parse_args()


def main() -> None:
    args = parse_args()
    procs = [int(x) for x in args.procs.split(",") if x.strip()]

    # Sanity checks
    if not args.mpi_only and not Path(SEQ_BIN).is_file():
        sys.exit(f"[ERROR] {SEQ_BIN} not found — run `make` first")
    if not args.seq_only and not Path(MPI_BIN).is_file():
        sys.exit(f"[ERROR] {MPI_BIN} not found — run `make` first")

    RESULTS_DIR.mkdir(parents=True, exist_ok=True)
    rows: list[dict] = []

    # ── Sequential ──────────────────────────────────────────────────────────
    if not args.mpi_only:
        print("\n━━━  Sequential  ━━━")
        t = benchmark("seq", [SEQ_BIN], args.runs)
        rows.append({"type": "seq", "np": 1, "time_s": f"{t:.6f}"})

    # ── MPI ─────────────────────────────────────────────────────────────────
    if not args.seq_only:
        for np in procs:
            print(f"\n━━━  MPI  -np {np}  ━━━")
            cmd = ["mpirun", "--oversubscribe", "-np", str(np), MPI_BIN]
            t = benchmark(f"mpi -np {np}", cmd, args.runs)
            rows.append({"type": "mpi", "np": np, "time_s": f"{t:.6f}"})

    # ── Write CSV ────────────────────────────────────────────────────────────
    with open(args.out, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=["type", "np", "time_s"])
        writer.writeheader()
        writer.writerows(rows)
    print(f"\n✓  Timings written to {args.out}")

    # ── Speedup table ────────────────────────────────────────────────────────
    seq_t = next((float(r["time_s"]) for r in rows if r["type"] == "seq"), None)
    if seq_t:
        print(f"\n{'type':<8} {'np':>4}  {'time (s)':>10}  {'speedup':>8}  {'efficiency':>10}")
        print("─" * 50)
        for r in rows:
            t = float(r["time_s"])
            np = int(r["np"])
            speedup    = seq_t / t
            efficiency = speedup / np * 100
            print(f"{r['type']:<8} {np:>4}  {t:>10.3f}  {speedup:>7.2f}x  {efficiency:>9.1f}%")


if __name__ == "__main__":
    main()