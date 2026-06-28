#!/usr/bin/env python3
"""Generate plots from histogram_simd.csv according to plot_plan.md."""

import csv
import os

INPUT_CSV = "histogram_simd.csv"
OUTPUT_PNG = "plot_lost_update_simd.png"


def read_histogram_csv(csv_path):
    rows = []
    with open(csv_path, newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for row in reader:
            rows.append(
                {
                    "mode": int(row["mode"]),
                    "event": row["event"].strip(),
                    "target_lost": int(row["target_lost"]),
                    "measured": float(row["measured"]),
                }
            )
    return rows


def mean(values):
    return sum(values) / len(values) if values else 0.0


def compute_mode_stats(rows):
    if len(rows) < 400:
        raise ValueError(
            f"Expected at least 400 data rows in {INPUT_CSV}, found {len(rows)}"
        )

    loss_little_values = [row["target_lost"] for row in rows[0:200]]
    loss_big_values = [row["target_lost"] for row in rows[200:400]]

    miss_little_values = [row["measured"] for row in rows[0:100]]
    instr_little_values = [row["measured"] for row in rows[100:200]]
    miss_big_values = [row["measured"] for row in rows[200:300]]
    instr_big_values = [row["measured"] for row in rows[300:400]]

    def stats(values):
        return {
            "values": values,
            "min": min(values) if values else 0.0,
            "max": max(values) if values else 0.0,
            "avg": mean(values),
        }

    return {
        "loss_little": stats(loss_little_values),
        "loss_big": stats(loss_big_values),
        "miss_little": stats(miss_little_values),
        "instr_little": stats(instr_little_values),
        "miss_big": stats(miss_big_values),
        "instr_big": stats(instr_big_values),
    }


def annotate_box_stats(ax, positions, stats_list, offset=0.0, color="#000000"):
    for pos, stat in zip(positions, stats_list):
        y_min = stat["min"]
        y_max = stat["max"]
        y_avg = stat["avg"]
        ax.text(pos + offset, y_min, f"min={y_min:.2f}", ha="center", va="top", fontsize=8, color=color)
        ax.text(pos + offset, y_avg, f"avg={y_avg:.2f}", ha="center", va="bottom", fontsize=8, color=color)
        ax.text(pos + offset, y_max, f"max={y_max:.2f}", ha="center", va="bottom", fontsize=8, color=color)


def plot(mode_stats, output_path):
    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise ImportError(
            "matplotlib is required to plot statistics. Install it with `pip install matplotlib`."
        ) from exc

    fig, axes = plt.subplots(nrows=1, ncols=2, figsize=(14, 6))

    # Subplot 1: lost-update distributions for little and big with min/max/avg annotations
    ax_lost = axes[0]
    bp_lost = ax_lost.boxplot(
        [mode_stats["loss_little"]["values"], mode_stats["loss_big"]["values"]],
        patch_artist=True,
        notch=True,
        showmeans=True,
        tick_labels=["little", "big"],
    )
    for patch, color in zip(bp_lost["boxes"], ["#1f77b4", "#ff7f0e"]):
        patch.set_facecolor(color)
        patch.set_alpha(0.5)
    ax_lost.set_title("Lost Updates by Mode")
    ax_lost.set_ylabel("target_lost")
    ax_lost.grid(axis="y", linestyle="--", alpha=0.5)
    annotate_box_stats(
        ax_lost,
        [1, 2],
        [mode_stats["loss_little"], mode_stats["loss_big"]],
        offset=0.0,
        color="#333333",
    )

    # Subplot 2: measured AVERAGE values with dual y-axis (barplots)
    ax_left = axes[1]
    ax_right = ax_left.twinx()

    labels = ["little", "big"]
    x = [0, 1]
    miss_avgs = [mode_stats["miss_little"]["avg"], mode_stats["miss_big"]["avg"]]
    instr_avgs = [mode_stats["instr_little"]["avg"], mode_stats["instr_big"]["avg"]]
    width = 0.35

    bars_left = ax_left.bar([xi - width / 2 for xi in x], miss_avgs, width=width, color="#1f77b4", alpha=0.8, label="miss")
    bars_right = ax_right.bar([xi + width / 2 for xi in x], instr_avgs, width=width, color="#ff7f0e", alpha=0.8, label="instr")

    ax_left.set_xticks(x)
    ax_left.set_xticklabels(labels)
    ax_left.set_ylabel("miss average")
    ax_right.set_ylabel("instr average")
    ax_left.set_title("Measured Averages by Mode")
    ax_left.grid(axis="y", linestyle="--", alpha=0.5)

    # Annotate bar values
    for rect, val in zip(bars_left, miss_avgs):
        h = val
        ax_left.text(rect.get_x() + rect.get_width() / 2, h, f"{h:.6f}", ha="center", va="bottom", fontsize=9, color="#1f77b4")
    for rect, val in zip(bars_right, instr_avgs):
        h = val
        ax_right.text(rect.get_x() + rect.get_width() / 2, h, f"{h:.6f}", ha="center", va="bottom", fontsize=9, color="#ff7f0e")

    fig.tight_layout()
    fig.savefig(output_path)
    plt.close(fig)


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    csv_path = os.path.join(script_dir, INPUT_CSV)
    output_path = os.path.join(script_dir, OUTPUT_PNG)

    rows = read_histogram_csv(csv_path)
    mode_stats = compute_mode_stats(rows)

    print("Computed statistics:")
    print(f"  loss_little min={mode_stats['loss_little']['min']:.2f} avg={mode_stats['loss_little']['avg']:.2f} max={mode_stats['loss_little']['max']:.2f}")
    print(f"  loss_big   min={mode_stats['loss_big']['min']:.2f} avg={mode_stats['loss_big']['avg']:.2f} max={mode_stats['loss_big']['max']:.2f}")
    print(f"  miss_little  min={mode_stats['miss_little']['min']:.6f} avg={mode_stats['miss_little']['avg']:.6f} max={mode_stats['miss_little']['max']:.6f}")
    print(f"  instr_little min={mode_stats['instr_little']['min']:.6f} avg={mode_stats['instr_little']['avg']:.6f} max={mode_stats['instr_little']['max']:.6f}")
    print(f"  miss_big     min={mode_stats['miss_big']['min']:.6f} avg={mode_stats['miss_big']['avg']:.6f} max={mode_stats['miss_big']['max']:.6f}")
    print(f"  instr_big    min={mode_stats['instr_big']['min']:.6f} avg={mode_stats['instr_big']['avg']:.6f} max={mode_stats['instr_big']['max']:.6f}")

    plot(mode_stats, output_path)
    print(f"Saved plot to {output_path}")


if __name__ == "__main__":
    main()
