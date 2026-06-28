"""Generate a CSV file from repeated runs of the local histogram program.

This script calls ./histogram ten times, parses its two-column comma-separated
output, and writes the results to lostupdate.csv with headers "big" and
"little".
"""

import csv
import os
import subprocess

RUNS = 100
CSV_FILENAME = "lostupdate.csv"
PLOT_FILENAME = "lostupdate_plot.png"
HISTOGRAM_PROGRAM = "histogram"


def run_histogram(program_path):
    result = subprocess.run(
        [program_path],
        capture_output=True,
        text=True,
        check=True,
    )
    output = result.stdout.strip()
    if not output:
        raise ValueError("histogram produced no output")

    parts = [part.strip() for part in output.split(",")]
    if len(parts) != 2:
        raise ValueError(f"unexpected histogram output: {output!r}")

    return int(parts[0]), int(parts[1])


def compute_stats(rows):
    if not rows:
        return {
            "big": {"min": 0.0, "max": 0.0, "avg": 0.0},
            "little": {"min": 0.0, "max": 0.0, "avg": 0.0},
        }

    big_values = [row["big"] for row in rows]
    little_values = [row["little"] for row in rows]
    return {
        "big": {
            "min": min(big_values),
            "max": max(big_values),
            "avg": sum(big_values) / len(big_values),
        },
        "little": {
            "min": min(little_values),
            "max": max(little_values),
            "avg": sum(little_values) / len(little_values),
        },
    }


def plot_statistics(rows, statistics, output_path):
    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise ImportError(
            "matplotlib is required to plot statistics. Install it with `pip install matplotlib`."
        ) from exc

    big_values = [row["big"] for row in rows]
    little_values = [row["little"] for row in rows]

    fig, axes = plt.subplots(nrows=1, ncols=2, figsize=(10, 5), sharey=False)

    for ax, values, label, color, key in zip(
        axes,
        [big_values, little_values],
        ["Big CPU [4-7]", "Little CPU [0-3]"],
        ["#1f77b4", "#ff7f0e"],
        ["big", "little"],
    ):
        box = ax.boxplot(
            values,
            labels=[label],
            patch_artist=True,
            notch=True,
            showmeans=True,
            meanline=False,
        )
        box["boxes"][0].set_facecolor(color)
        box["boxes"][0].set_alpha(0.5)
        for median in box["medians"]:
            median.set_color("black")
            median.set_linewidth(1.5)
        if "means" in box:
            mean = box["means"][0]
            mean.set_marker("D")
            mean.set_markeredgecolor("black")
            mean.set_markerfacecolor("white")

        stat = statistics[key]
        ax.text(
            1,
            stat["max"],
            f"max={stat['max']:.0f}",
            ha="center",
            va="bottom",
            fontsize=8,
            color="black",
        )
        ax.text(
            1,
            stat["min"],
            f"min={stat['min']:.0f}",
            ha="center",
            va="top",
            fontsize=8,
            color="black",
        )
        ax.text(
            1,
            stat["avg"],
            f"avg={stat['avg']:.2f}",
            ha="center",
            va="bottom",
            fontsize=8,
            color="black",
        )
        ax.set_ylabel("Lost Updates")
        ax.grid(axis="y", linestyle="--", alpha=0.5)

    #fig.suptitle("Boxplot Lost Updates untuk Big dan Little CPU")
    fig.tight_layout(rect=[0, 0.03, 1, 0.95])
    plt.savefig(output_path)
    plt.close()


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    histogram_path = os.path.join(script_dir, HISTOGRAM_PROGRAM)

    rows = []
    for run_index in range(1, RUNS + 1):
        big, little = run_histogram(histogram_path)
        rows.append({"big": big, "little": little})
        print(f"Run {run_index}: big={big}, little={little}")

    csv_path = os.path.join(script_dir, CSV_FILENAME)
    with open(csv_path, mode="w", newline="", encoding="utf-8") as csv_file:
        writer = csv.DictWriter(csv_file, fieldnames=["big", "little"])
        writer.writeheader()
        writer.writerows(rows)

    statistics = compute_stats(rows)
    print("Statistics:")
    print(
        f"  Big   - min={statistics['big']['min']:.2f}, avg={statistics['big']['avg']:.2f}, max={statistics['big']['max']:.2f}"
    )
    print(
        f"  Little - min={statistics['little']['min']:.2f}, avg={statistics['little']['avg']:.2f}, max={statistics['little']['max']:.2f}"
    )

    plot_path = os.path.join(script_dir, PLOT_FILENAME)
    plot_statistics(rows, statistics, plot_path)
    print(f"Saved plot to {plot_path}")


if __name__ == "__main__":
    main()
