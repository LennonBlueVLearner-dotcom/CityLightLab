"""Render the actual 3D Night district. The MP4 encoder is optional.
Run in the repository root. --stills uses 2x2 subpixel rays for every shot.
"""
import argparse
import concurrent.futures as futures
import os
from pathlib import Path
import subprocess
import tempfile
from render import render

# Key, camera, water level, use offline lens pass
STILLS = [('avenue',0,1,True),('puddles',1,1,True),('crossing',2,1,True),
          ('coupe',3,1,True),('skyline',4,1,True),('market',5,1,True),('rail',6,1,True),
          ('direct',0,1,False),('dry',1,0,False),('patches',1,.65,False),
          ('wet',1,1,False),('coverage',1,1,False)]
# Track in district metres (X,Y,Z), yaw / pitch / horizontal FOV in degrees.
SHOTS = [
    ((-3.08,-.28,2.35, 1,10.4,88),(-.65,.13,1.34, -.7,.6,89)),
    ((5.75,-5.77,1.61, -13,1,74),(7.74,-5.18,1.46, -23,1.5,77)),
    ((4.93,4.09,1.43, -23,.4,83),(5.32,3.08,1.12,-14.6,2,80)),
    ((.51,-.51,.82,-4,-11.5,82),(-2.63,0,1.52,0,1,91))]

def camera(t):
    seg=min(len(SHOTS)-1,int(t))
    u=t-seg
    s=.4*u+.6*u*u*(3-2*u)
    return [a+(b-a)*s for a,b in zip(*SHOTS[seg])]

def write_track(path,fps):
    with path.open('w',encoding='ascii') as track:
        for index in range(3*len(SHOTS)*fps):
            moment=index/fps
            print(int(index%(3*fps)==0),moment,*camera(moment/3),file=track)

def shoot(c,folder,index):
    path=folder/f'{index:04d}.rgb'
    moment=index/c.fps
    track=camera(moment/3)
    cmd=[c.exe,'render',path,c.video_width,c.video_ss,2,3,14,1,0,31,9,1,1023,7,*track,moment]
    out=subprocess.run(list(map(str,cmd)),capture_output=True)
    if out.returncode or path.stat().st_size!=c.video_width*(c.video_width*9//16)*3:
        raise RuntimeError(f'frame {index} failed: {out.stderr!r}')
    return path

def shoot_group(c,folder,start,end):
    if c.legacy:
        return [shoot(c,folder,j) for j in range(start,end)]
    cut=start//(3*c.fps)*(3*c.fps)
    command=[c.exe,'night-sequence','track.txt',start,end,cut,c.video_width,c.video_ss]
    out=subprocess.run(list(map(str,command)),cwd=folder,capture_output=True)
    if out.returncode:
        raise RuntimeError(f'frames {start}..{end-1} failed: {out.stderr[-500:]!r}')
    return [folder/f'{j:04d}.rgb' for j in range(start,end)]

def movie(c):
    n=3*len(SHOTS)*c.fps
    cmd=[c.ffmpeg,'-hide_banner','-loglevel','error','-f','rawvideo','-pixel_format','rgb24',
         '-video_size',f'{c.video_width}x{c.video_width*9//16}','-framerate',str(c.fps),'-i','-',
         '-vf','scale=out_color_matrix=bt709,format=yuv420p','-colorspace','bt709','-color_primaries',
         'bt709','-color_trc','bt709','-c:v','libx264','-preset','fast','-threads','4','-crf','16',
         '-movflags','+faststart','-an','-y',str(c.output/('Night-V5.mp4' if c.legacy else 'Night.mp4'))]
    with tempfile.TemporaryDirectory() as work, futures.ThreadPoolExecutor(c.jobs) as pool:
        folder=Path(work)
        write_track(folder/'track.txt',c.fps)
        batch=1 if c.legacy else 6
        # Only a bounded number of raw frames ever exists. Keep output order.
        pending={}
        with subprocess.Popen(cmd,stdin=subprocess.PIPE) as proc:
            try:
                for i in range(0,n,batch):
                    while len(pending)<c.jobs+2 and i+len(pending)*batch<n:
                        j=i+len(pending)*batch
                        pending[j]=pool.submit(shoot_group,c,folder,j,min(j+batch,n))
                    for path in pending.pop(i).result():
                        data=path.read_bytes()
                        if len(data)!=c.video_width*(c.video_width*9//16)*3:
                            raise RuntimeError(f'Incomplete frame {path.name}')
                        proc.stdin.write(data)
                        path.unlink()
                    if (i+batch)%12==0: print(f'Frame {i+batch}/{n}',flush=True)
            finally:
                proc.stdin.close()
            if proc.wait(): raise RuntimeError("FFmpeg failed")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,default=Path('.work/preview.exe'))
    parser.add_argument('--output',type=Path,default=Path('.work/retest/Night'))
    parser.add_argument('--stills',action='store_true')
    parser.add_argument('--movie',action='store_true')
    parser.add_argument('--legacy',action='store_true',help='Use the V5 independent-frame renderer for the movie')
    parser.add_argument('--audit',action='store_true',help='Compare consecutive lighting tables on the same visible samples')
    parser.add_argument('--ffmpeg',default='ffmpeg')
    parser.add_argument('--fps',type=int,choices=(24,25,30),default=24)
    parser.add_argument('--jobs',type=int,default=min(6,os.cpu_count() or 1))
    parser.add_argument('--width',type=int,default=1920)
    parser.add_argument('--ss',type=int,default=2)
    parser.add_argument('--video-width',type=int,default=1280)
    parser.add_argument('--video-ss',type=int,help='Square root of samples per pixel, default 3 for motion or 2 for legacy')
    c=parser.parse_args()
    if c.video_ss is None: c.video_ss=2 if c.legacy else 3
    if not 1<=c.jobs<=24 or c.video_width%32 or c.width%16:
        parser.error('Use 1..24 jobs, video width divisible by 32 and still width divisible by 16.')
    c.exe=c.exe.resolve()
    c.output.mkdir(exist_ok=True,parents=True)
    def one(params):
        key,view,wet,film=params
        render(c.exe,c.output/(key+'.png'),width=c.width,ss=c.ss,scene=7,view=14+view,
               k=2,wet=wet,flags=511 if key=='coverage' else 255,film=film)
        return key
    if c.audit:
        track=c.output/'track.txt'
        write_track(track,c.fps)
        for mode,name in enumerate(('before','after')):
            with (c.output/(name+'.csv')).open('wb') as fp:
                subprocess.run([c.exe,'night-audit',track,str(mode)],stdout=fp,stderr=subprocess.PIPE,check=True)
    if c.stills or not (c.movie or c.audit):
        with futures.ThreadPoolExecutor(c.jobs) as pool:
            for name in pool.map(one,STILLS): print(name,flush=True)
    if c.movie: movie(c)

if __name__=='__main__':
    main()
