#!/usr/bin/env python3
"""
scripts/plot.py
===============
Reads results/timings.csv and produces:
  - results/plots/performance.png  (bar chart + speedup line + efficiency)

Usage:
    python3 scripts/plot.py [timings.csv] [plots_dir]

Or called automatically by run_tests.sh.
"""

import sys
import csv
from pathlib import Path

import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.gridspec as gridspec
from matplotlib.patches import FancyBboxPatch

# ---------------------------------------------------------------------------
# Paths
# ---------------------------------------------------------------------------
TIMINGS_CSV = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("results/timings.csv")
PLOTS_DIR   = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("results/plots")
PLOTS_DIR.mkdir(parents=True, exist_ok=True)

# ---------------------------------------------------------------------------
# Load data
# ---------------------------------------------------------------------------
rows = list(csv.DictReader(open(TIMINGS_CSV)))
if not rows:
    sys.exit(f"[ERROR] {TIMINGS_CSV} is empty")

seq_t    = next((float(r["time_s"]) for r in rows if r["type"] == "seq"), None)
mpi_rows = [r for r in rows if r["type"] == "mpi"]

if seq_t is None:
    sys.exit("[ERROR] No sequential row found in CSV")

mpi_np   = [int(r["np"])        for r in mpi_rows]
mpi_t    = [float(r["time_s"])  for r in mpi_rows]
speedups = [seq_t / t           for t in mpi_t]
effics   = [s / n * 100         for s, n in zip(speedups, mpi_np)]

all_labels  = ["seq"] + [f"mpi\n-np {n}" for n in mpi_np]
all_times   = [seq_t] + mpi_t
all_colors  = ["#4A90D9"] + ["#E84C3D" if s >= 1 else "#F39C12" for s in speedups]

# ---------------------------------------------------------------------------
# Style
# ---------------------------------------------------------------------------
plt.rcParams.update({
    "font.family":      "monospace",
    "axes.spines.top":  False,
    "axes.spines.right":False,
    "axes.grid":        True,
    "grid.alpha":       0.25,
    "grid.linestyle":   "--",
    "figure.facecolor": "#0F1117",
    "axes.facecolor":   "#161B22",
    "axes.labelcolor":  "#C9D1D9",
    "xtick.color":      "#C9D1D9",
    "ytick.color":      "#C9D1D9",
    "text.color":       "#C9D1D9",
    "axes.titlecolor":  "#E6EDF3",
    "grid.color":       "#30363D",
})

# ---------------------------------------------------------------------------
# Figure layout: 3 rows
#   [0] bar chart — render times
#   [1] speedup line
#   [2] parallel efficiency
# ---------------------------------------------------------------------------
fig = plt.figure(figsize=(11, 12), facecolor="#0F1117")
fig.suptitle(
    "Ray Tracer Performance Benchmark",
    fontsize=16, fontweight="bold", color="#E6EDF3", y=0.97,
)
gs = gridspec.GridSpec(3, 1, figure=fig, hspace=0.55,
                       top=0.93, bottom=0.06, left=0.10, right=0.95)

# ── 1. Render time bar chart ─────────────────────────────────────────────
ax1 = fig.add_subplot(gs[0])
bars = ax1.bar(all_labels, all_times, color=all_colors,
               width=0.55, edgecolor="#30363D", linewidth=0.8, zorder=3)

# Annotate bars with time value
for bar, t in zip(bars, all_times):
    ax1.text(
        bar.get_x() + bar.get_width() / 2,
        bar.get_height() + max(all_times) * 0.01,
        f"{t:.2f}s",
        ha="center", va="bottom", fontsize=9, color="#C9D1D9",
    )

ax1.set_ylabel("Render time (s)")
ax1.set_title("Render Time  —  lower is better", fontsize=11, pad=8)
ax1.set_ylim(0, max(all_times) * 1.18)

# ── 2. Speedup ───────────────────────────────────────────────────────────
ax2 = fig.add_subplot(gs[1])

x = np.array(mpi_np, dtype=float)
ax2.plot(x, speedups, marker="o", color="#58A6FF", linewidth=2,
         markersize=7, zorder=4, label="actual speedup")
ax2.plot(x, x, linestyle="--", color="#3FB950", linewidth=1.5,
         alpha=0.6, label="ideal (linear) speedup")

for xi, sp in zip(mpi_np, speedups):
    ax2.annotate(
        f"{sp:.2f}x",
        (xi, sp), textcoords="offset points", xytext=(6, 4),
        fontsize=9, color="#58A6FF",
    )

ax2.set_xticks(mpi_np)
ax2.set_xticklabels([f"-np {n}" for n in mpi_np])
ax2.set_ylabel("Speedup (vs sequential)")
ax2.set_title("Speedup  —  higher is better", fontsize=11, pad=8)
ax2.legend(fontsize=9, facecolor="#161B22", edgecolor="#30363D",
           labelcolor="#C9D1D9")
ax2.set_ylim(bottom=0)

# ── 3. Parallel efficiency ───────────────────────────────────────────────
ax3 = fig.add_subplot(gs[2])

bar_colors = ["#3FB950" if e >= 75 else "#F39C12" if e >= 50 else "#E84C3D"
              for e in effics]
bars3 = ax3.bar([f"-np {n}" for n in mpi_np], effics,
                color=bar_colors, width=0.55,
                edgecolor="#30363D", linewidth=0.8, zorder=3)

# 100% reference line
ax3.axhline(100, linestyle="--", color="#3FB950", linewidth=1.2,
            alpha=0.5, label="100% (ideal)")
ax3.axhline(75,  linestyle=":",  color="#F39C12", linewidth=1.0,
            alpha=0.5, label="75% threshold")

for bar, e in zip(bars3, effics):
    ax3.text(
        bar.get_x() + bar.get_width() / 2,
        bar.get_height() + 1.5,
        f"{e:.0f}%",
        ha="center", va="bottom", fontsize=9, color="#C9D1D9",
    )

ax3.set_ylabel("Parallel efficiency (%)")
ax3.set_title("Parallel Efficiency  —  closer to 100% is better", fontsize=11, pad=8)
ax3.set_ylim(0, 120)
ax3.legend(fontsize=9, facecolor="#161B22", edgecolor="#30363D",
           labelcolor="#C9D1D9")

# ── Footer annotation ─────────────────────────────────────────────────────
fig.text(
    0.5, 0.01,
    f"Sequential baseline: {seq_t:.3f}s  |  samples=16  |  resolution=1920×1080",
    ha="center", fontsize=8, color="#8B949E",
)

# ---------------------------------------------------------------------------
# Save
# ---------------------------------------------------------------------------
out = PLOTS_DIR / "performance.png"
fig.savefig(out, dpi=150, bbox_inches="tight", facecolor=fig.get_facecolor())
print(f"[plot.py] saved → {out}")