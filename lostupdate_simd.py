"""
Program ini mengotomasi proses pengukuran lost updates pada CPU Big dan Little menggunakan program histogram_simd.
Program ini akan menjalankan histogram_simd sebanyak 100 kali untuk setiap mode (0 untuk Little CPU, 1 untuk Big CPU) dan event (cache atau instr), kemudian menyimpan hasilnya ke dalam file CSV.
Setelah itu, program ini akan menghitung statistik (min, max, avg) untuk setiap mode dan event, dan menampilkan boxplot dari lost updates dan measured untuk setiap mode.
Program histogram_simd menerima dua argumen: mode (0 untuk Little CPU, 1 untuk Big CPU) dan event (nama event yang diukur).
Program ini akan menjalankan histogram_simd sebanyak 100 kali untuk setiap mode dan event, dan menyimpan hasilnya ke dalam file CSV.
Kemudian, program ini akan menghitung statistik (min, max, avg) untuk setiap mode dan event, dan menampilkan boxplot dari lost updates dan measured (cache atau instr) untuk setiap mode.
Panggil program histogram_simd dengan argumen mode 0 dan event "cache" terlebih dahulu,
kemudian panggil program histogram_simd dengan argumen mode 0 dan event "instr",
selanjutnya panggil program histogram_simd dengan argumen mode 1 dan event "cache",
dan terakhir panggil program histogram_simd dengan argumen mode 1 dan event "instr".
Gunakan matplotlib untuk menampilkan boxplot dari lost updates dan measured untuk setiap mode.
Gunakan subplot untuk menampilkan boxplot dari lost updates dan measured untuk setiap mode.
"""

import csv
import os
import subprocess

RUNS = 10
CSV_FILENAME = "histogram_simd.csv"
PLOT_FILENAME = "lostupdate_simd_plot.png"
HISTOGRAM_PROGRAM = "histogram_simd"
MODES = [(0, "Little"), (1, "Big")]
EVENTS = ["cache", "instr"]


def run_histogram_simd(program_path, mode, event):
    result = subprocess.run(
        [program_path, str(mode), event],
        capture_output=True,
        text=True,
        check=True,
    )
    output = result.stdout.strip()
    if not output:
        raise ValueError("histogram_simd produced no output")

    parts = [part.strip() for part in output.split(",")]
    if len(parts) != 2:
        raise ValueError(f"unexpected histogram_simd output: {output!r}")

    target_lost = int(parts[0])
    measured = float(parts[1])
    return target_lost, measured


def compute_stats(rows):
    stats = {}
    for mode, mode_name in MODES:
        stats[mode_name] = {}
        for event in EVENTS:
            values = [row["target_lost"] for row in rows if row["mode"] == mode and row["event"] == event]
            measured_values = [row["measured"] for row in rows if row["mode"] == mode and row["event"] == event]
            if values:
                stats[mode_name][event] = {
                    "target_lost": {
                        "min": min(values),
                        "max": max(values),
                        "avg": sum(values) / len(values),
                    },
                    "measured": {
                        "min": min(measured_values),
                        "max": max(measured_values),
                        "avg": sum(measured_values) / len(measured_values),
                    },
                }
            else:
                stats[mode_name][event] = {
                    "target_lost": {"min": 0.0, "max": 0.0, "avg": 0.0},
                    "measured": {"min": 0.0, "max": 0.0, "avg": 0.0},
                }
    return stats


def plot_statistics(rows, stats, output_path):
    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise ImportError(
            "matplotlib is required to plot statistics. Install it with `pip install matplotlib`."
        ) from exc
    # Create a row per mode. Left: lost-updates boxplot (cache vs instr) with mean annotations.
    # Right: measured values with dual y-axis (cache on left, instr on right) for that mode.
    n_modes = len(MODES)
    fig, axes = plt.subplots(nrows=n_modes, ncols=2, figsize=(14, 6 * n_modes), sharey=False)
    # Normalize axes indexing for single-mode case
    if n_modes == 1:
        axes = [axes]

    for idx, (mode, mode_name) in enumerate(MODES):
        # Gather lost and measured data per event for this mode
        cache_lost = [row["target_lost"] for row in rows if row["mode"] == mode and row["event"] == "cache"]
        instr_lost = [row["target_lost"] for row in rows if row["mode"] == mode and row["event"] == "instr"]
        cache_meas = [row["measured"] for row in rows if row["mode"] == mode and row["event"] == "cache"]
        instr_meas = [row["measured"] for row in rows if row["mode"] == mode and row["event"] == "instr"]

        # Left subplot: lost-updates boxplot (cache vs instr)
        ax_lost = axes[idx][0]
        bp = ax_lost.boxplot([cache_lost, instr_lost], patch_artist=True, notch=True, showmeans=True, labels=["cache", "instr"])
        colors = ["#1f77b4", "#ff7f0e"]
        for patch, color in zip(bp.get("boxes"), colors):
            patch.set_facecolor(color)
            patch.set_alpha(0.5)
        ax_lost.set_title(f"Lost Updates — {mode_name}")
        ax_lost.set_ylabel("Lost Updates")
        ax_lost.grid(axis="y", linestyle="--", alpha=0.5)
        # Annotate mean values above each box
        means = [ (sum(cache_lost)/len(cache_lost)) if cache_lost else 0.0, (sum(instr_lost)/len(instr_lost)) if instr_lost else 0.0 ]
        for i, m in enumerate(means, start=1):
            ax_lost.text(i, m, f"mean={m:.2f}", ha="center", va="bottom", fontsize=9)

        # Right subplot: measured values with dual y-axis
        ax_meas = axes[idx][1]
        # Plot cache measured on left axis at x position 1
        bp_cache = ax_meas.boxplot(cache_meas, positions=[1], widths=0.6, patch_artist=True, notch=True, showmeans=True)
        for patch in bp_cache.get("boxes"):
            patch.set_facecolor("#1f77b4")
            patch.set_alpha(0.5)
        ax_meas.set_xlim(0.5, 2.5)
        ax_meas.set_xticks([1, 2])
        ax_meas.set_xticklabels(["cache", "instr"])
        ax_meas.set_title(f"Measured — {mode_name}")
        ax_meas.set_ylabel("cache measured")
        ax_meas.grid(axis="y", linestyle="--", alpha=0.5)
        # annotate cache mean
        if cache_meas:
            cm = sum(cache_meas) / len(cache_meas)
            ax_meas.text(1, cm, f"mean={cm:.4f}", ha="center", va="bottom", fontsize=9, color="#1f77b4")

        # Twin axis for instr measured at x position 2
        ax_meas2 = ax_meas.twinx()
        bp_instr = ax_meas2.boxplot(instr_meas, positions=[2], widths=0.6, patch_artist=True, notch=True, showmeans=True)
        for patch in bp_instr.get("boxes"):
            patch.set_facecolor("#ff7f0e")
            patch.set_alpha(0.5)
        ax_meas2.set_ylabel("instr measured")
        if instr_meas:
            im = sum(instr_meas) / len(instr_meas)
            ax_meas2.text(2, im, f"mean={im:.4f}", ha="center", va="bottom", fontsize=9, color="#ff7f0e")

    fig.tight_layout()
    plt.savefig(output_path)
    plt.close()


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    histogram_path = os.path.join(script_dir, HISTOGRAM_PROGRAM)

    rows = []
    for mode, mode_name in MODES:
        for event in EVENTS:
            for run_index in range(1, RUNS + 1):
                target_lost, measured = run_histogram_simd(histogram_path, mode, event)
                rows.append(
                    {
                        "mode": mode,
                        "mode_name": mode_name,
                        "event": event,
                        "target_lost": target_lost,
                        "measured": measured,
                    }
                )
                print(
                    f"Mode={mode_name} Event={event} Run={run_index}/{RUNS}: target_lost={target_lost}, measured={measured:.6f}"
                )

    csv_path = os.path.join(script_dir, CSV_FILENAME)
    with open(csv_path, mode="w", newline="", encoding="utf-8") as csv_file:
        fieldnames = ["mode", "mode_name", "event", "target_lost", "measured"]
        writer = csv.DictWriter(csv_file, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)

    stats = compute_stats(rows)
    print("Statistics:")
    for mode_name in [name for _, name in MODES]:
        print(f"Mode {mode_name}:")
        for event in EVENTS:
            target_stats = stats[mode_name][event]["target_lost"]
            measured_stats = stats[mode_name][event]["measured"]
            print(
                f"  Event={event}: lost[min={target_stats['min']:.0f}, avg={target_stats['avg']:.2f}, max={target_stats['max']:.0f}] "
                f"measured[min={measured_stats['min']:.6f}, avg={measured_stats['avg']:.6f}, max={measured_stats['max']:.6f}]"
            )

    plot_path = os.path.join(script_dir, PLOT_FILENAME)
    plot_statistics(rows, stats, plot_path)
    print(f"Saved plot to {plot_path}")


if __name__ == "__main__":
    main()
