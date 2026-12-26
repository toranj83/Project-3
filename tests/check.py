#!/usr/bin/env python3
"""Runs edge cases and every mode combination, then replays events.csv."""
import csv, itertools, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIN = ROOT / "minijudge"

def rows(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f))

def check(name, mode, board, **opt):
    o = dict(queue=4, workers=8, slots=3, cpu=8, mem=16, gpu=2, readers=3)
    o.update(opt)
    jobs = rows(ROOT / "workloads" / name)
    bad = {int(j["id"]) for j in jobs
           if any(int(j[k]) > o[k] for k in ("cpu", "mem", "gpu"))}
    with tempfile.TemporaryDirectory() as out:
        args = [str(BIN), "--input", str(ROOT / "workloads" / name), "--out", out,
                "--mode", mode, "--board", board]
        for k, v in o.items():
            args += [f"--{k}", str(v)]
        subprocess.run(args, check=True, timeout=120)
        s, = rows(Path(out) / "summary.csv")
        res, ev = rows(Path(out) / "results.csv"), rows(Path(out) / "events.csv")

    good = {int(j["id"]): j for j in jobs if int(j["id"]) not in bad}
    assert sorted(int(r["id"]) for r in res) == sorted(good), "not exactly once"
    assert all(r["accepted"] == good[int(r["id"])]["accepted"] for r in res)
    assert int(s["input"]) == len(jobs) == int(s["rejected"]) + int(s["completed"])
    assert int(s["rejected"]) == len(bad) and int(s["completed"]) == len(res)
    assert int(s["accepted"]) == sum(int(r["accepted"]) for r in res)
    assert s["bad_reads"] == "0"

    last, fifo, used, active = 0.0, [], (0, 0, 0), 0
    for e in ev:
        t, n, i = float(e["time_ms"]), e["event"], int(e["id"])
        a, b, c = (int(e[k]) for k in "abc")
        assert t >= last, "time went backwards"
        last = t
        if n == "enqueue":
            fifo.append(i)
            assert a == len(fifo) <= o["queue"]
        elif n == "dequeue":
            assert fifo.pop(0) == i and a == len(fifo), "FIFO broken"
        elif n.startswith("resource_"):
            assert 0 <= a <= o["cpu"] and 0 <= b <= o["mem"] and 0 <= c <= o["gpu"]
            used = (a, b, c)
        elif n.startswith("slot_"):
            assert 0 <= a <= o["slots"]
            active = a
        elif n.startswith(("read_", "write_")):
            assert b in (0, 1) and (b == 0 or a == 0), "reader with writer"
            if board == "global":
                assert a <= 1 and c == 0
            elif n == "read_enter":
                assert c == 0, "reader entered while a writer waited"
    assert not fifo and used == (0, 0, 0) and active == 0

count = 0
for name, mode, board in itertools.product(
        ["mixed.csv", "empty.csv", "invalid.csv", "burst.csv", "gpu_busy.csv", "light.csv"],
        ["slots", "multi"], ["global", "rw"]):
    for opt in ({}, {"queue": 1}, {"gpu": 0}):
        check(name, mode, board, **opt)
        count += 1
for mode, board in itertools.product(["slots", "multi"], ["global", "rw"]):
    check("mixed.csv", mode, board, readers=0, workers=1, slots=1)
    count += 1
assert subprocess.run([str(BIN), "counter"], capture_output=True, text=True).stdout == \
    "Expected=2000 Broken=1000 Fixed=2000 FetchAdd=2000\n"
with tempfile.TemporaryDirectory() as d:
    header = "id,user,cpu,mem,gpu,duration_ms,accepted\n"
    for text in ["bad\n", header + "1,1,1,1,0,1,2\n", header + "1,1,1,1,0,1,1\n" * 2,
                 header + "1,1,-1,1,0,1,1\n", header + "1,1,1,1,0,1\n"]:
        p = Path(d) / "x.csv"
        p.write_text(text)
        r = subprocess.run([str(BIN), "--input", str(p), "--out", d], capture_output=True)
        assert r.returncode != 0 and r.stderr
        count += 1
print(f"OK: {count} cases passed")
