"""
Make the comparison charts for the report from results/benchmark.csv.

    pip install matplotlib
    python3 scripts/plot_results.py

Writes:
    results/time_vs_workers.png   total time per version, one panel per n
    results/speedup.png           speed-up over the sequential naive version
    results/summary.md            the averaged numbers as a Markdown table
"""
import csv
import os
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
RESULTS = os.path.join(HERE, "..", "results")
CSV_PATH = os.path.join(RESULTS, "benchmark.csv")


def load():
    runs = defaultdict(list)  # (version, n, workers) -> [total times]
    with open(CSV_PATH, newline="") as f:
        for row in csv.DictReader(f):
            key = (row["version"], int(row["n"]), int(row["workers"]))
            runs[key].append(float(row["total_s"]))
    return {k: sum(v) / len(v) for k, v in runs.items()}


def main():
    if not os.path.exists(CSV_PATH):
        sys.exit("Run scripts/run_benchmarks.sh first.")
    avg = load()
    sizes = sorted({n for (_, n, _) in avg})
    workers = sorted({w for (v, _, w) in avg if v in ("openmp", "mpi")})

    # ---- Markdown table ----
    lines = ["| n | Seq naive (s) | Seq Cannon (s) | workers | OpenMP (s) | MPI (s) | OpenMP speed-up | MPI speed-up |",
             "|---|---|---|---|---|---|---|---|"]
    for n in sizes:
        base = avg.get(("sequential_naive", n, 1))
        seqc = avg.get(("sequential", n, 1))
        for w in workers:
            o, m = avg.get(("openmp", n, w)), avg.get(("mpi", n, w))
            fmt = lambda x: f"{x:.4f}" if x is not None else "-"
            sp = lambda x: f"{base / x:.2f}x" if (x and base) else "-"
            lines.append(f"| {n} | {fmt(base)} | {fmt(seqc)} | {w} | {fmt(o)} | {fmt(m)} | {sp(o)} | {sp(m)} |")
    with open(os.path.join(RESULTS, "summary.md"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))

    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        sys.exit("matplotlib is not installed: table written, charts skipped.")

    # ---- time vs workers ----
    cols = min(len(sizes), 2)
    rows = (len(sizes) + cols - 1) // cols
    fig, axes = plt.subplots(rows, cols, figsize=(6 * cols, 4 * rows), squeeze=False)
    for ax, n in zip(axes.flat, sizes):
        for version, label, marker in (("openmp", "OpenMP", "o"), ("mpi", "MPI", "s")):
            ys = [avg.get((version, n, w)) for w in workers]
            ax.plot(workers, ys, marker=marker, label=label)
        if ("sequential_naive", n, 1) in avg:
            ax.axhline(avg[("sequential_naive", n, 1)], ls="--", c="gray", label="Sequential (naive)")
        if ("sequential", n, 1) in avg:
            ax.axhline(avg[("sequential", n, 1)], ls=":", c="black", label="Sequential Cannon")
        ax.set_title(f"n = {n}")
        ax.set_xlabel("threads / processes")
        ax.set_ylabel("total time (s)")
        ax.set_xticks(workers)
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    for ax in list(axes.flat)[len(sizes):]:
        ax.axis("off")
    fig.tight_layout()
    fig.savefig(os.path.join(RESULTS, "time_vs_workers.png"), dpi=150)

    # ---- speed-up ----
    fig, ax = plt.subplots(figsize=(7, 4.5))
    for n in sizes:
        base = avg.get(("sequential_naive", n, 1))
        if not base:
            continue
        for version, style in (("openmp", "-o"), ("mpi", "--s")):
            ys = [base / avg[(version, n, w)] if (version, n, w) in avg else None for w in workers]
            ax.plot(workers, ys, style, label=f"{version.upper() if version == 'mpi' else 'OpenMP'} n={n}")
    ax.plot(workers, workers, c="gray", lw=0.8, label="ideal")
    ax.set_xlabel("threads / processes")
    ax.set_ylabel("speed-up vs sequential")
    ax.set_xticks(workers)
    ax.grid(alpha=0.3)
    ax.legend(fontsize=7, ncol=2)
    fig.tight_layout()
    fig.savefig(os.path.join(RESULTS, "speedup.png"), dpi=150)
    print("Charts written to results/")


if __name__ == "__main__":
    main()
