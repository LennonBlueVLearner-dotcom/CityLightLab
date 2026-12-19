"""Build a labelled 1/3-speed split-screen from the original and corrected MP4.
Cuts, crops and slow-down are identical on both sides. No optical flow.
"""
from pathlib import Path
import argparse
import subprocess
from night_video_check import find_ffmpeg

# First frame (inclusive), last (exclusive), crop in source pixels.
SHOTS = [
    (100, 140, 0, 88, 500, 460, "夜市立柱", "留意左侧金属柱与摊位前的木柱"),
    (230, 254, 742, 206, 400, 368, "红色尾灯", "观察车尾下方水面上的红色光斑"),
    (252, 284, 188, 254, 500, 460, "迎面车灯", "观察左侧白色倒影与旁边的紫色招牌"),
]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--folder',type=Path,default=Path('Results/Night'))
    parser.add_argument('--ffmpeg',default=find_ffmpeg())
    parser.add_argument('--font',type=Path,default=Path('C:/Windows/Fonts/msyhbd.ttc'))
    args=parser.parse_args()
    font=args.font.resolve().as_posix().replace(':','\\:')
    if not args.font.is_file(): parser.error('Pass a Chinese font using --font')
    def label(s,x,y,size=24,color='f0f5ff'):
        return f"drawtext=fontfile='{font}':text='{s}':fontsize={size}:fontcolor=0x{color}:x={x}:y={y}"
    graph=[]
    for i in range(2):
        graph.append(f'[{i}:v]split=3[a{i}0][a{i}1][a{i}2]')
    for j,(begin,end,x,y,w,h,title,desc) in enumerate(SHOTS):
        for i in range(2):
            graph.append(f'[a{i}{j}]trim=start_frame={begin}:end_frame={end},setpts=PTS-STARTPTS,'
                         f'crop={w}:{h}:{x}:{y},scale=620:570:flags=lanczos[v{i}{j}]')
        graph.append(f'[v0{j}][v1{j}]hstack,pad=1280:720:20:80:0x0a111e,'
                     'drawbox=x=638:y=80:w=4:h=570:color=0x0a111e:t=fill,'
                     +label('V5   原版',26,24,27,'ff97b2')+','
                     +label('V6   修复后',662,24,27,'6aeee4')+','
                     +label('0'+str(j+1)+'    '+title,28,672,24,'e9f1ff')+','
                     +label(desc,255,673,22,'aebed5')+','
                     +label('1 / 3   倍速',1128,674,21,'70e7e8')+f'[clip{j}]')
    graph.append('[clip0][clip1][clip2]concat=n=3:v=1:a=0,settb=1/24,setpts=3*N,'
                 'fps=24,tpad=stop_mode=clone:stop=3,trim=end_frame=288,format=yuv420p[v]')
    root=args.folder
    subprocess.run([str(args.ffmpeg),'-loglevel','error','-i',root/'Night-V5.mp4','-i',root/'Night.mp4',
                    '-filter_complex',';'.join(graph),'-map','[v]','-an','-c:v','libx264','-preset','fast',
                    '-threads','4','-crf','15','-movflags','+faststart','-y',root/'Before-After.mp4'],check=True)

if __name__=='__main__':
    main()
