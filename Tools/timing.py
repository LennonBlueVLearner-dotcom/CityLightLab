"""Repeat the core-only CPU test without overlapping the render runs."""
import argparse
import csv
from pathlib import Path
import re
import statistics
import subprocess

parser=argparse.ArgumentParser()
parser.add_argument('--exe',default='.work/preview.exe')
parser.add_argument('--output',default='.work/retest/timing.csv')
cfg=parser.parse_args()
rows={}
for run in range(5):
    report = subprocess.check_output([str(Path(cfg.exe).resolve()),'cost'],text=True)
    for a,b,c in re.findall(r'K=(\d) policy=(\d) ([\d.]+) ms',report):
        rows.setdefault((a,b),[]).append(float(c))
assert len(rows)==12
target=Path(cfg.output)
target.parent.mkdir(exist_ok=True,parents=True)
with target.open('w', newline='', encoding='utf-8') as out:
    w=csv.writer(out)
    w.writerow(['K','policy','run1','run2','run3','run4','run5','median_ms'])
    for (k,m),ts in rows.items():
        label=['nearest','centre','footprint','pavement'][int(m)]
        w.writerow([k,label,*ts,statistics.median(ts)])
        print(k,label,ts,statistics.median(ts))
