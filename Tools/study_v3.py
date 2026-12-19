"""Reproduce CityLight V3 views and paired GPU queries with Python 3.10+.
Use --gpu only on Windows hardware. Run alone for comparable timings.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import statistics
import shutil
import struct
import subprocess
import sys
import tempfile
from render import render

CASES=[('street',0,5),('tilted',3,8),('overlap',4,8),('posts',5,8),('four',6,8)]
MASKS={'v2':7,'full':63,'fast':127}
ROOT=Path(__file__).resolve().parent

def run(*parts):
    subprocess.run(list(map(str,parts)),check=True)

def pictures(cfg):
    for name,scene,view in CASES:
        for version,flags in MASKS.items():
            print(name,version,flush=True)
            render(cfg.exe,cfg.output/(name+'-'+version+'.png'),width=cfg.width,ss=cfg.ss,scene=scene,
                   view=view,flags=flags,k=4 if scene==6 else 2)
    for name,scene,view in [('detail',4,10),('rail',5,11)]:
        for version in ('v2','fast'):
            render(cfg.exe,cfg.output/(name+'-'+version+'.png'),width=cfg.width,ss=cfg.ss,scene=scene,
                   view=view,flags=MASKS[version])

def compare_raw(first,second):
    a=first.read_bytes()
    b=second.read_bytes()
    assert len(a)==len(b)
    count=0
    diff=0.
    over=0
    for (x,y,z,w),(r,g,s,t) in zip(struct.iter_unpack('<4e',a),struct.iter_unpack('<4e',b)):
        assert w==t
        if w==0: continue
        count+=1
        diff+=(x-r)**2+(y-g)**2+(z-s)**2
        over+=max(abs(x-r),abs(y-g),abs(z-s))>.02
    return count,math.sqrt(diff/(3*count)),100*over/count

def gpu_case(cfg,name,scene,view,out,writer):
    w=cfg.gpu_width
    k=4 if scene==6 else 2
    with tempfile.TemporaryDirectory() as root:
        inputs={key:Path(root)/key for key in MASKS}
        for key,path in inputs.items():
            path.mkdir()
            run(cfg.exe,'gpu',path,w,view,scene,MASKS[key],k)
        for base in ['v2','full']:
            key=name+'-'+base
            temp=Path(root)
            cmd=[sys.executable,ROOT/'gpu_time.py','--v2',inputs[base],'--v3',inputs['fast'],
                '--output',temp/(key+'.json'),'--width',w,'--height',w*9//16,
                '--draws',cfg.draws,'--prime',cfg.prime,'--pairs',cfg.pairs,'--k',k,'--raw']
            if base=='full': cmd+=['--reference']
            run(*cmd)
            for suffix in ['.json','-v2.png','-v3.png']:
                shutil.copyfile(temp/(key+suffix),out/(key+suffix))
            d=json.loads((out/(key+'.json')).read_text())
            assert len(set(d['pixels_crc32'].values()))==1
            assert not d['adapter']['warp'] and d['adapter']['driver_type']=='HARDWARE'
            # Combine consecutive AB and BA to cancel a systematic first/second
            # effect BEFORE taking ratios. Never remove slow valid windows.
            times=d['samples_ms']
            assert len(times)%2==0
            blocks=[]
            for a,b in zip(times[::2],times[1::2]):
                assert a['order']==b['order'][::-1]
                blocks.append(tuple((a[v]+b[v])*.5 for v in ['v2','v3']))
            t0,t1=[statistics.median(v) for v in zip(*blocks)]
            pct=sorted(100*(v/u-1) for u,v in blocks)
            half=statistics.median(pct)
            p10,p90=statistics.quantiles(pct,n=10,method='inclusive')[::8]
            gpu_a=temp/(key+'-v2.rgba16f')
            gpu_b=temp/(key+'-v3.rgba16f')
            count,rmse,diff=compare_raw(gpu_a,gpu_b)
            assert count==d['receiver_pixels']['v3']
            # Keep both PNG readbacks per pair. Large raw intermediates are
            # confined to the generated temporary directory.
            writer.writerow([name,base,len(blocks),count,f'{t0:.6f}',f'{t1:.6f}',f'{half:.3f}',
                f'{p10:.3f}',f'{p90:.3f}',f'{rmse:.7f}',f'{diff:.4f}'])

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe',type=Path,default=Path('.work/preview.exe'))
    p.add_argument('--output',type=Path,default=Path('.work/retest/V3'))
    p.add_argument('--width',type=int,default=1440)
    p.add_argument('--ss',type=int,default=2)
    p.add_argument('--pictures',action='store_true')
    p.add_argument('--gpu',action='store_true')
    p.add_argument('--cpu',action='store_true')
    p.add_argument('--viewer',action='store_true',help='Rebuild the offline viewer using an existing gpu.csv')
    p.add_argument('--gpu-width',type=int,default=960)
    p.add_argument('--draws',type=int,default=12)
    p.add_argument('--prime',type=int,default=64)
    p.add_argument('--pairs',type=int,default=48)
    cfg=p.parse_args()
    if cfg.pairs<4 or cfg.pairs%2: p.error('--pairs must be even and at least 4')
    cfg.exe=cfg.exe.resolve()
    cfg.output.mkdir(parents=True,exist_ok=True)
    if not (cfg.pictures or cfg.gpu or cfg.cpu or cfg.viewer): cfg.cpu=True
    if cfg.cpu:
        result=subprocess.check_output([str(cfg.exe),'v3-tests'],text=True)
        (cfg.output/'checks.txt').write_text(result,encoding='utf-8')
        with (cfg.output/'cpu.csv').open('w',encoding='utf-8',newline='') as f:
            writer=csv.writer(f)
            for batch in range(3):
                rows=list(csv.reader(subprocess.check_output([str(cfg.exe),'v3-cost'],text=True).splitlines()))
                if batch==0: writer.writerow(rows[0])
                for r in rows[1:]:
                    r[3]=str(int(r[3])+6*batch)
                    writer.writerow(r)
    if cfg.pictures: pictures(cfg)
    if cfg.gpu:
        if sys.platform!='win32': p.error('GPU tests require hardware D3D11')
        out=cfg.output/'GPU'
        out.mkdir(exist_ok=True)
        with (cfg.output/'gpu.csv').open('w',encoding='utf-8',newline='') as f:
            writer=csv.writer(f)
            writer.writerow(['scene','baseline','abba_groups','receiver_pixels','base_median_ms',
                'fast_median_ms','median_delta_pct','p10_delta_pct','p90_delta_pct',
                'linear_rmse','max_channel_diff_gt_0.02_pct'])
            for args in CASES:
                gpu_case(cfg,*args,out,writer)
                f.flush()
    if cfg.viewer or cfg.gpu:
        template=(ROOT/'compare_v3.template.html').read_text(encoding='utf-8')
        with (cfg.output/'gpu.csv').open(encoding='utf-8') as source:
            data=list(csv.DictReader(source))
        viewer=template.replace('__TIMES__',json.dumps(data,separators=(',',':')))
        message='遮挡缓存额外占用 256 KiB 纹理空间。'
        if (cfg.output/'cpu.csv').exists():
            with (cfg.output/'cpu.csv').open(encoding='utf-8') as source:
                cpu=list(csv.DictReader(source))
            for motion,label in [('eye','移动相机'),('car','车辆行驶')]:
                samples=[statistics.median(float(r['ms_per_update']) for r in cpu if r['scene']=='0' and r['motion']==motion and r['flags']==f) for f in ('7','127')]
                message+=f' 街道 CPU 更新中位数（{label}）{samples[0]:.3f} → {samples[1]:.3f} ms。'
        viewer=viewer.replace('__CPU__',json.dumps(message))
        viewer=viewer.replace('960 × 540',f'{cfg.gpu_width} × {cfg.gpu_width*9//16}')
        viewer=viewer.replace('24 组交替',f'{cfg.pairs//2} 组交替').replace('Intel 集成显卡','本次测试显卡')
        viewer=viewer.replace('1440 × 810',f'{cfg.width} × {cfg.width*9//16}')
        (cfg.output/'compare.html').write_text(viewer,encoding='utf-8')

if __name__=='__main__': main()
