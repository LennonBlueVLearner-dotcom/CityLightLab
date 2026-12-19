"""Generate the matched CityLight V2 comparisons with the portable C++ renderer."""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib
from render import chunk, render

# name, view, scene, feature masks before & after
PAIRS = [
    ('street', 5, 0, 0, 7),
    ('seam', 3, 0, 0, 1),
    ('letters', 6, 0, 3, 7),
    ('sunset', 7, 0, 3, 7),
    ('wall', 8, 1, 3, 7),
    ('screen', 8, 2, 5, 7),
]

def export_atlas(exe, out):
    with tempfile.TemporaryDirectory() as temp:
        raw = Path(temp)/'atlas.rgba'
        subprocess.run([str(Path(exe).resolve()), 'atlas', str(raw)], check=True)
        rgba = raw.read_bytes()
    assert len(rgba)==512*512*4
    bgra = bytearray(rgba)
    bgra[::4], bgra[2::4] = rgba[2::4], rgba[::4]
    header = struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,512,512,32,0x28)
    (out/'Atlas-linear.tga').write_bytes(header+bgra)
    # Only the PNG preview gets a display transfer function.
    def srgb(x):
        return round(255*(12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055))
    preview=rgba.translate(bytes(srgb(i/255) for i in range(256)))
    lines=b''.join(b'\0'+preview[i:i+2048] for i in range(0,len(rgba),2048))
    info=struct.pack('!2I5B',512,512,8,6,0,0,0)
    (out/'Atlas.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',info)+
                                  chunk(b'sRGB',b'\0')+chunk(b'IDAT',zlib.compress(lines))+chunk(b'IEND',b''))

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--exe',default='.work/preview.exe')
    parser.add_argument('--output',type=Path,default=Path('.work/retest/V2'))
    parser.add_argument('--width',type=int,default=1440)
    parser.add_argument('--ss',type=int,default=2)
    cfg=parser.parse_args()
    cfg.output.mkdir(parents=True,exist_ok=True)
    export_atlas(cfg.exe,cfg.output)
    def shot(name, view, scene, flags):
        print(name,flush=True)
        render(cfg.exe,cfg.output/(name+'.png'),width=cfg.width,ss=cfg.ss,k=2,policy=3,
               view=view,scene=scene,flags=flags)
    for name, view, scene, before, after in PAIRS:
        shot(name+'-before',view,scene,before)
        shot(name+'-after',view,scene,after)
    shot('original',5,0,-1)
    shot('overview',0,0,7)
    for name, view, scene in [('street',5,0),('wall',8,1)]:
        render(cfg.exe,cfg.output/(name+'-K1.png'),width=cfg.width,ss=cfg.ss,k=1,policy=3,
               view=view,scene=scene,flags=7)

if __name__=='__main__':
    main()
