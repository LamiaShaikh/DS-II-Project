#!/usr/bin/env python3
"""
plot_results.py
===============

Reads the CSVs produced by ./sketch all and renders one PNG per experiment.

Usage:
    python3 scripts/plot_results.py results plots

Requires: pandas, matplotlib.
"""
import sys
import os
import pandas as pd
import matplotlib.pyplot as plt


def plot_pooling(results_dir, plots_dir):
    """Objective 2 -- bias vs variance across z."""
    df = pd.read_csv(os.path.join(results_dir, "pooling.csv"))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 5))

    for sketch, style in [("CMS", "o-"), ("CS", "s--")]:
        sub = df[df["sketch"] == sketch]
        ax1.plot(sub["z"], sub["mean_bias"], style, label=sketch)
        ax2.plot(sub["z"], sub["std_err"],   style, label=sketch)

    ax1.axhline(0, color="gray", lw=0.5)
    ax1.set_xlabel("Zipfian z-parameter")
    ax1.set_ylabel("Mean relative error (bias)")
    ax1.set_title("Bias: CMS over-estimates; CS ~ unbiased")
    ax1.legend(); ax1.grid(alpha=0.3)

    ax2.set_xlabel("Zipfian z-parameter")
    ax2.set_ylabel("Std of relative error")
    ax2.set_title("Variance: CS higher variance than CMS")
    ax2.legend(); ax2.grid(alpha=0.3)

    fig.suptitle("Objective 2: Pooling Analysis (Min-pool vs Median-pool)")
    fig.tight_layout()
    fig.savefig(os.path.join(plots_dir, "plots/pooling.png"), dpi=150)
    plt.close(fig)


def plot_noise(results_dir, plots_dir):
    """Objective 3 -- Top-K precision & rank agreement."""
    df = pd.read_csv(os.path.join(results_dir, "noise.csv"))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 5))

    for sketch, style in [("CMS", "o-"), ("CS", "s--")]:
        sub = df[df["sketch"] == sketch]
        ax1.plot(sub["z"], sub["precision_at_k"], style, label=sketch)
        ax2.plot(sub["z"], sub["rank_error"],     style, label=sketch)

    ax1.set_xlabel("Zipfian z-parameter")
    ax1.set_ylabel("Precision@K")
    ax1.set_ylim(0, 1.05)
    ax1.set_title("Top-K Membership Accuracy")
    ax1.legend(); ax1.grid(alpha=0.3)

    ax2.set_xlabel("Zipfian z-parameter")
    ax2.set_ylabel("Avg position error (lower = better)")
    ax2.set_title("Rank Agreement with True Top-K")
    ax2.legend(); ax2.grid(alpha=0.3)

    fig.suptitle("Objective 3: Noise Evaluation (Sketch Noise on Top-K)")
    fig.tight_layout()
    fig.savefig(os.path.join(plots_dir, "plots/noise.png"), dpi=150)
    plt.close(fig)


def plot_memory(results_dir, plots_dir):
    """Objective 4 -- memory footprint vs skew."""
    df = pd.read_csv(os.path.join(results_dir, "memory.csv"))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 5))

    for sketch, style in [("CMS", "o-"), ("CS", "s--")]:
        sub = df[df["sketch"] == sketch]
        ax1.plot(sub["z"], sub["counters"],    style, label=sketch)
        ax2.plot(sub["z"], sub["avg_rel_err"], style, label=sketch)

    ax1.set_xlabel("Zipfian z-parameter")
    ax1.set_ylabel("Total counters (w * d)")
    ax1.set_title("Memory Required for (eps=0.01, delta=0.01)")
    ax1.set_yscale("log")
    ax1.legend(); ax1.grid(alpha=0.3, which="both")

    ax2.set_xlabel("Zipfian z-parameter")
    ax2.set_ylabel("Avg rel error on top-K")
    ax2.set_yscale("log")
    ax2.set_title("Empirical Accuracy at Those Dimensions")
    ax2.legend(); ax2.grid(alpha=0.3, which="both")

    fig.suptitle("Objective 4: Memory Efficiency vs Data Skew")
    fig.tight_layout()
    fig.savefig(os.path.join(plots_dir, "plots/memory.png"), dpi=150)
    plt.close(fig)


def plot_throughput(results_dir, plots_dir):
    """Objective 1 -- events per second."""
    df = pd.read_csv(os.path.join(results_dir, "throughput.csv"))

    fig, ax = plt.subplots(figsize=(8, 5))
    labels = [f"{r.sketch}\n{r.distribution}" for _, r in df.iterrows()]
    ax.bar(labels, df["events_per_sec"] / 1e6)
    ax.set_ylabel("Events per second (millions)")
    ax.set_title("Objective 1: Single-pass Throughput (CMS vs CS)")
    ax.grid(alpha=0.3, axis="y")
    fig.tight_layout()
    fig.savefig(os.path.join(plots_dir, "plots/throughput.png"), dpi=150)
    plt.close(fig)


def main():
    if len(sys.argv) != 3:
        print("usage: plot_results.py <results_dir> <plots_dir>")
        sys.exit(1)
    results_dir, plots_dir = sys.argv[1], sys.argv[2]
    os.makedirs(plots_dir, exist_ok=True)

    plot_throughput(results_dir, plots_dir)
    plot_pooling(results_dir, plots_dir)
    plot_noise(results_dir, plots_dir)
    plot_memory(results_dir, plots_dir)
    print(f"Plots written to {plots_dir}/")


if __name__ == "__main__":
    main()
