"""Median of each metric over the 3 runs of every configuration."""
import csv
from pathlib import Path
from statistics import median, mean

RUNS = Path(__file__).resolve().parent.parent / "runs"
rows = lambda p: list(csv.DictReader(open(p, newline="")))
KEYS = ["completed", "elapsed_ms", "full_elapsed_ms", "throughput", "mean_queue_ms",
        "mean_resource_ms", "mean_commit_wait_ms", "reads", "bad_reads"]

for cfg in ["q1", "w1", "w4", "w8", "gpu1", "gpu2", "cpu16", "mixed",
            "global15", "rw15", "global0", "rw0"]:
    data = {}
    for d in sorted((RUNS / cfg).iterdir()):
        s = rows(d / "summary.csv")[0]
        ev = rows(d / "events.csv")
        m = {k: float(s[k]) for k in KEYS}
        m["max_readers"] = max([int(e["a"]) for e in ev if e["event"] == "read_enter"], default=0)
        m["max_queue"] = max([int(e["a"]) for e in ev if e["event"] == "enqueue"], default=0)
        if cfg == "mixed":
            res = rows(d / "results.csv")
            for label, need in [("light", ("1", "2", "0")), ("heavy", ("2", "6", "1"))]:
                m[label + "_resource_ms"] = mean(float(r["resource_ms"]) for r in res
                                                 if (r["cpu"], r["mem"], r["gpu"]) == need)
        for k, v in m.items():
            data.setdefault(k, []).append(v)
    print(cfg, " ".join(f"{k}={median(v):.2f}" for k, v in data.items()))
