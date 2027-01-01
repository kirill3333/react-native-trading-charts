"""Summarize the physical-device Metal benchmark. Only numbered reports are complete runs."""
import argparse
import json
from math import ceil
from pathlib import Path
from statistics import median


def metrics(run):
    init, present = run["initMs"], run["presentMs"]
    intervals = run["intervalMs"]
    if len(init) != 11 or len(present) != 11 or len(intervals) != 120 or not run["gpuMs"]:
        raise ValueError("Incomplete benchmark run")
    repeats = [v for v in present[1:] if v > 0]
    return [init[0], median(init[1:]), present[0] or None, median(repeats) if repeats else None,
            1000 * run["cpuMs"] / sum(intervals)]


def percentiles(samples):
    ordered = sorted(samples)
    return [ordered[ceil(len(samples) * p / 100) - 1] for p in (50, 95, 99)]


def summarize(folder):
    paths = sorted(path for path in folder.glob("*.json") if path.stem.isdecimal())
    if not paths:
        raise ValueError(f"No numbered reports in {folder}")
    runs = [json.loads(path.read_text()) for path in paths]
    if len({run["run"] for run in runs}) != len(runs):
        raise ValueError("Duplicate launch identifier")
    print(f"\n{folder} ({len(runs)} processes)")
    print("run   init   repeat   present   repeat   CPU ms/s   thermal   library   pipelines")
    for path, run in zip(paths, runs):
        print(f"{path.stem:>3}", *(f"{x:8.3f}" if x else "       -" for x in metrics(run)), run["thermal"],
              run.get("shaderSource", "-"), run.get("pipelines", "-"))
    columns = [[v for v in col if v is not None] for col in zip(*map(metrics, runs))]
    print("med", *(f"{median(col):8.3f}" if col else "       -" for col in columns))
    print("Missing presentation times:", sum(run["presentMs"].count(0) for run in runs))
    for key in ("gpuMs", "intervalMs"):
        samples = [value for run in runs for value in run[key]]
        print(key, len(samples), "samples p50/p95/p99", *(f"{v:.4f}" for v in percentiles(samples)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", type=Path, nargs="+")
    for directory in parser.parse_args().folders:
        summarize(directory)
