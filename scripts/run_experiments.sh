# Every configuration 3 times, each run in its own folder under runs/
set -euo pipefail
cd "$(dirname "$0")/.."
make -s
rm -rf runs
run() { local name=$1; shift; for i in 1 2 3; do ./minijudge --out "runs/$name/$i" "$@"; done; }
W=workloads
run q1 --input $W/burst.csv --queue 1 --workers 8 --mode slots --board global
for n in 1 4 8; do run w$n --input $W/light.csv --mode slots --board global --readers 0 --queue 4 --slots 3 --workers $n; done
run gpu1  --input $W/gpu_busy.csv --mode multi --board global --gpu 1
run gpu2  --input $W/gpu_busy.csv --mode multi --board global --gpu 2
run cpu16 --input $W/gpu_busy.csv --mode multi --board global --gpu 1 --cpu 16
run mixed --input $W/mixed.csv --mode multi --board rw
for ms in 15 0; do for b in global rw; do run $b$ms --mode multi --board $b --readers 6 --read-ms $ms; done; done
python3 scripts/analyze.py | tee runs/medians.txt