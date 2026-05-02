#!/usr/bin/env bash
# =============================================================================
# run_tests.sh  —  Build, benchmark, and plot sequential vs MPI ray tracer
# =============================================================================
set -euo pipefail

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
RUNS=3                          # median over N runs per configuration
MPI_PROCS=(1 2 4 6)             # -np values to test
RESULTS_DIR="results"
TIMINGS_CSV="${RESULTS_DIR}/timings.csv"
PLOTS_DIR="${RESULTS_DIR}/plots"
SEQ_BIN="bin/seq"
MPI_BIN="bin/mpi"

# Colours for terminal output
RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'
CYAN='\033[0;36m'; BOLD='\033[1m'; NC='\033[0m'

log()  { echo -e "${CYAN}[run_tests]${NC} $*"; }
ok()   { echo -e "${GREEN}[  OK  ]${NC} $*"; }
warn() { echo -e "${YELLOW}[ WARN ]${NC} $*"; }
die()  { echo -e "${RED}[ FAIL ]${NC} $*" >&2; exit 1; }

# ---------------------------------------------------------------------------
# Dependency checks
# ---------------------------------------------------------------------------
log "Checking dependencies…"
command -v mpirun  >/dev/null 2>&1 || die "mpirun not found (install openmpi)"
command -v python3 >/dev/null 2>&1 || die "python3 not found"
python3 -c "import matplotlib, numpy" 2>/dev/null \
    || die "Python packages missing — run: pip3 install matplotlib numpy"

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
log "Building binaries…"
make -j"$(nproc)" 2>&1 | sed 's/^/  /' \
    || die "Build failed — fix compilation errors first"
[[ -x "$SEQ_BIN" ]] || die "$SEQ_BIN not found after build"
[[ -x "$MPI_BIN" ]] || die "$MPI_BIN not found after build"
ok "Build complete"

# ---------------------------------------------------------------------------
# Directory setup
# ---------------------------------------------------------------------------
mkdir -p data/outputs/seq data/outputs/mpi "${PLOTS_DIR}" "${RESULTS_DIR}"

# ---------------------------------------------------------------------------
# Helper: run a command N times, print each elapsed time, return median
# ---------------------------------------------------------------------------
# Usage: run_timed <runs> <output_var> <cmd...>
run_timed() {
    local runs=$1; local -n _out=$2; shift 2
    local times=()
    for ((i=1; i<=runs; i++)); do
        local t_start t_end elapsed
        t_start=$(date +%s%N)
        "$@" 2>&1 | grep -E "render time|seconds" || true
        t_end=$(date +%s%N)
        elapsed=$(echo "scale=3; ($t_end - $t_start) / 1000000000" | bc)
        times+=("$elapsed")
        log "  run $i/$runs → ${elapsed}s"
    done
    # Sort and pick median
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    local mid=$(( (runs - 1) / 2 ))
    _out="${sorted[$mid]}"
}

# ---------------------------------------------------------------------------
# Write CSV header
# ---------------------------------------------------------------------------
echo "type,np,time_s" > "$TIMINGS_CSV"

# ---------------------------------------------------------------------------
# Sequential benchmark
# ---------------------------------------------------------------------------
echo ""
echo -e "${BOLD}━━━  Sequential  ━━━${NC}"
seq_time=""
run_timed "$RUNS" seq_time "$SEQ_BIN"
echo "seq,1,${seq_time}" >> "$TIMINGS_CSV"
ok "Sequential median: ${seq_time}s"

# ---------------------------------------------------------------------------
# MPI benchmarks
# ---------------------------------------------------------------------------
for np in "${MPI_PROCS[@]}"; do
    echo ""
    echo -e "${BOLD}━━━  MPI  -np ${np}  ━━━${NC}"
    mpi_time=""
    run_timed "$RUNS" mpi_time mpirun --oversubscribe -np "$np" "$MPI_BIN"
    echo "mpi,${np},${mpi_time}" >> "$TIMINGS_CSV"
    ok "MPI -np ${np} median: ${mpi_time}s"
done

# ---------------------------------------------------------------------------
# Plot
# ---------------------------------------------------------------------------
echo ""
log "Generating plots…"
python3 scripts/plot.py "$TIMINGS_CSV" "$PLOTS_DIR"
ok "Plots saved to ${PLOTS_DIR}/"

# ---------------------------------------------------------------------------
# Summary table
# ---------------------------------------------------------------------------
echo ""
echo -e "${BOLD}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo -e "${BOLD}  Results summary${NC}"
echo -e "${BOLD}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
printf "  %-12s  %-6s  %-12s  %s\n" "type" "np" "time (s)" "speedup"
echo "  ──────────────────────────────────────────────"
python3 - "$TIMINGS_CSV" <<'PYEOF'
import sys, csv
rows = list(csv.DictReader(open(sys.argv[1])))
seq_t = next(float(r["time_s"]) for r in rows if r["type"] == "seq")
for r in rows:
    t = float(r["time_s"])
    sp = f"{seq_t/t:.2f}x" if r["type"] == "mpi" else "1.00x"
    print(f"  {r['type']:<12}  {r['np']:<6}  {t:<12.3f}  {sp}")
PYEOF
echo -e "${BOLD}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo ""
ok "All done.  CSV → ${TIMINGS_CSV}   PNG → ${PLOTS_DIR}/performance.png"