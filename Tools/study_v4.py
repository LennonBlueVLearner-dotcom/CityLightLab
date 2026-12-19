"""Reproduce V4. Use --pictures for CPU views. Run --gpu alone on Windows hardware."""
import argparse
import csv
import json
from pathlib import Path
import statistics as stats
import struct
import subprocess
import sys
import tempfile
from render import render

TOOLS = Path(__file__).resolve().parent
# Key, layout, shot, wetness, K. The same cameras are measured and rendered.
CASES = [('dry',0,5,0,2),('patch',0,5,.6,2),('street',0,5,1,2),
         ('pools',0,12,.6,2),('tilted',3,8,1,2),('detail',4,10,1,2),
         ('posts',5,8,1,2),('four',6,8,1,4)]
MASKS = ('patch','pools','street','tilted','detail')

def run(*cmd, **kwargs):
    return subprocess.run([str(x) for x in cmd], check=True, **kwargs)

def pictures(c):
    for key,layout,shot,wet,k in CASES:
        for version,flags in [('v3',127),('v4',255),('mask',511)]:
            if version=='mask' and key not in MASKS:
                continue
            print(key,version,flush=True)
            render(c.exe,c.output/f'{key}-{version}.png',width=c.width,ss=c.ss,flags=flags,
                   scene=layout,view=shot,wet=wet,k=k)
    # Editable, linear, top-left origin BGRA TGA for WaterOverride.
    with tempfile.TemporaryDirectory() as w:
        run(c.exe,'gpu','.',64,5,0,127,2,1,cwd=w)
        rgba=bytearray((Path(w)/'water.bin').read_bytes())
        assert len(rgba)==256*256*4
        rgba[0::4],rgba[2::4]=rgba[2::4],rgba[0::4]
        head=struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,256,256,32,0x28)
        (c.output/'Water-linear.tga').write_bytes(head+rgba)

def measure(c,case,out):
    key,layout,shot,wet,k=case
    width=c.gpu_width
    dest=out/f'{key}.json'
    with tempfile.TemporaryDirectory() as w:
        run(c.exe,'gpu','.',width,shot,layout,127,k,wet,cwd=w)
        run(sys.executable,TOOLS/'gpu_time.py','--water','--v2',w,'--v3',w,'--wet',wet,'--k',k,
            '--output',dest,'--width',width,'--height',width*9//16,'--pairs',c.pairs,
            '--draws',c.draws,'--prime',c.prime)
    data=json.loads(dest.read_text(encoding='utf-8'))
    assert not data['adapter']['warp'] and data['adapter']['driver_type']=='HARDWARE'
    assert len(set(data['pixels_crc32'].values()))==len(set(data['receiver_pixels'].values()))==1
    samples=data['samples_ms']
    assert len(samples)==c.pairs
    blocks=[]
    for a,b in zip(samples[::2],samples[1::2]):
        assert a['order']==b['order'][::-1]
        blocks.append(tuple((a[v]+b[v])*.5 for v in ('v3','v4')))
    base,new=map(stats.median,zip(*blocks))
    delta=[100*(b/a-1) for a,b in blocks]
    low,high=stats.quantiles(delta,n=10,method='inclusive')[::8]
    return [key,layout,shot,wet,k,len(blocks),data['receiver_pixels']['v4'],
            f'{base:.6f}',f'{new:.6f}',f'{stats.median(delta):.3f}',f'{low:.3f}',f'{high:.3f}']

def viewer(out):
    with (out/'gpu.csv').open(encoding='utf-8') as f:
        rows=list(csv.DictReader(f))
    assert [d['scene'] for d in rows]==[r[0] for r in CASES]
    assert (out/'gpu_check.csv').is_file()
    for row in rows:
        key=row['scene']
        final=json.loads((out/'GPU'/f'{key}.json').read_text(encoding='utf-8'))
        row['device']=final['adapter']['name']
        row['resolution']=str(final['width'])+' × '+str(final['height'])
        row['runs']=[]
        for name in ('Run1','Run2'):
            path=out/name/'gpu.csv'
            if path.is_file():
                with path.open(encoding='utf-8') as f:
                    record=next(d for d in csv.DictReader(f) if d['scene']==key)
                row['runs'].append(dict(name=name,**record))
        row['median_all']=stats.median(float(t['median_delta_pct']) for t in row['runs']+[row])
    source=(TOOLS/'compare_v4.template.html').read_text(encoding='utf-8')
    (out/'compare.html').write_text(source.replace('__TIMES__',json.dumps(rows)),encoding='utf-8')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe',type=Path,default=Path('.work/preview.exe'))
    p.add_argument('--output',type=Path,default=Path('.work/retest/V4'))
    p.add_argument('--width',type=int,default=1440)
    p.add_argument('--ss',type=int,default=2)
    p.add_argument('--gpu-width',type=int,default=960)
    p.add_argument('--draws',type=int,default=12)
    p.add_argument('--prime',type=int,default=64)
    p.add_argument('--pairs',type=int,default=48)
    for opt in ('pictures','gpu','viewer'):
        p.add_argument('--'+opt,action='store_true')
    c=p.parse_args()
    if c.pairs%2 or c.pairs<4:
        p.error('--pairs must be even and at least four')
    c.exe=c.exe.resolve()
    c.output.mkdir(exist_ok=True,parents=True)
    if c.pictures or c.gpu or not c.viewer:
        result=run(c.exe,'v4-tests',stdout=subprocess.PIPE,text=True)
        (c.output/'checks.txt').write_text(result.stdout,encoding='utf-8',newline='\n')
        print(result.stdout,flush=True)
    if c.pictures:
        pictures(c)
    if c.gpu:
        gpu=c.output/'GPU'
        gpu.mkdir(exist_ok=True)
        with (c.output/'gpu.csv').open('w',encoding='utf-8',newline='') as f:
            writer=csv.writer(f)
            writer.writerow(['scene','layout','shot','wet','k','blocks','pixels','v3_ms','v4_ms',
                             'median_delta_pct','p10_pct','p90_pct'])
            for case in CASES:
                writer.writerow(measure(c,case,gpu))
                f.flush()
        run(sys.executable,TOOLS/'water_gpu_check.py','--exe',c.exe,'--output',c.output/'gpu_check.csv')
        result=run(sys.executable,TOOLS/'check_hlsl.py',stdout=subprocess.PIPE,text=True)
        (c.output/'hlsl.txt').write_text(result.stdout,encoding='utf-8',newline='\n')
    if c.viewer:
        viewer(c.output)

if __name__=='__main__':
    main()
