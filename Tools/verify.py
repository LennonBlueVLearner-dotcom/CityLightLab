"""Run all core checks and report pooled pixel RMSE across both camera sets."""
import argparse
import csv
import math
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
args = argparse.ArgumentParser()
args.add_argument('--exe', default='.work/preview.exe')
args.add_argument('--output', default='.work/retest')
cfg = args.parse_args()
out = Path(cfg.output)
out.mkdir(parents=True, exist_ok=True)
exe = str(Path(cfg.exe).resolve())

def capture(name, *command):
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(result.stdout + result.stderr or 'Command failed')
    (out / name).write_text(result.stdout, encoding='utf-8', newline='\n')
    if not name.endswith('csv'):
        print(result.stdout.rstrip())

capture('checks.txt', exe, 'test')
(out / 'V3').mkdir(exist_ok=True)
capture('V3/checks.txt', exe, 'v3-tests')
(out / 'V4').mkdir(exist_ok=True)
capture('V4/checks.txt', exe, 'v4-tests')
(out / 'Night').mkdir(exist_ok=True)
capture('Night/checks.txt', exe, 'night-tests')
capture('Night/stability.txt', exe, 'stability-tests')
if sys.platform == 'win32':
    capture('hlsl.txt', sys.executable, str(root / 'Tools/check_hlsl.py'))
(out / 'V2').mkdir(exist_ok=True)
capture('V2/seams.csv', exe, 'edges')
capture('V2/cost.csv', exe, 'upgrade-cost')
with (out/'V2/seams.csv').open(encoding='utf-8') as f:
    edges = {int(row['flags']):row for row in csv.DictReader(f)}
    for i in [0,6]:
        assert int(edges[i]['paired_points']) > 0 and edges[i]['paired_points']==edges[i+1]['paired_points']
        assert float(edges[i+1]['mean_rgb_jump']) < float(edges[i]['mean_rgb_jump'])
    assert float(edges[1]['band_rgb_rmse']) < float(edges[0]['band_rgb_rmse'])
    print("Mean seam jump",edges[0]['mean_rgb_jump'],"->",edges[1]['mean_rgb_jump'])
capture('motion.txt', exe, 'motion')
capture('cpu.txt', exe, 'cost')
capture('quality.csv', exe, 'bench')
capture('holdout.csv', exe, 'holdout')

data = {}
for file in ['quality.csv','holdout.csv']:
    with (out / file).open(encoding='utf-8') as source:
        rows = list(csv.DictReader(source))
    assert len(rows) == 90
    by_id = {(r['surface'],int(r['k']),r['policy']):r for r in rows}
    assert len(by_id) == 90
    for (surface,k,policy), row in by_id.items():
        assert 0 <= float(row['spec_energy_pct']) <= 100.01
        if policy == 'pavement' and surface != 'total':
            expected = 'footprint' if surface in ['road','marble'] else 'centre'
            assert row['rgb_rmse'] == by_id[surface,k,expected]['rgb_rmse']
        data.setdefault((surface,k,policy), []).append((int(row['pixels']),float(row['rgb_rmse'])))

with (out / 'pooled.csv').open('w', newline='', encoding='utf-8') as target:
    writer=csv.writer(target)
    writer.writerow(['surface','k','policy','pixels','pooled_rgb_rmse'])
    for key, pair in data.items():
        assert len(pair)==2
        n=sum(a for a,b in pair)
        error=math.sqrt(sum(a*b*b for a,b in pair)/n)
        writer.writerow([*key,n,f'{error:.6f}'])
        if key[0]=='total': print(*key,n,f'{error:.6f}')
