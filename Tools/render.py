"""Run CPU preview, convert linear-shaded sRGB bytes to a lossless PNG. Standard library."""
import argparse
import binascii
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

def chunk(name, data):
    return struct.pack('!I', len(data)) + name + data + struct.pack('!I', binascii.crc32(name + data))

def render(exe, output, width=1280, ss=2, k=2, policy=3, view=0, wet=1, day=0, mask=31, car=9, exposure=1, flags=255, scene=0, atlas=None, film=False):
    if (flags not in range(-1,128) and flags not in (255,511)) or scene not in range(8) or k not in (0,1,2,4):
        raise ValueError("Use --flags -1..127, 255 or 511, --scene 0..7 and --k 0, 1, 2 or 4")
    if not 0 <= wet <= 1:
        raise ValueError("Use --wet 0..1.")
    if film:
        if scene!=7 or flags!=255:
            raise ValueError("Film preview requires --scene 7 --flags 255.")
        flags=1023
    if k==0 and flags!=-1:
        raise ValueError("The all-light reference uses the original model. Use --flags -1 --k 0.")
    if flags==-1 and scene!=0:
        raise ValueError("The original geometry exists only in --scene 0.")
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / 'image.rgb'
        extra=[]
        if atlas is not None:
            if flags<0:
                raise ValueError("--atlas requires the V2 scene")
            data=Path(atlas).read_bytes()
            header=struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,512,512,32,0x28)
            if not data.startswith(header) or len(data)!=len(header)+512*512*4:
                raise ValueError("Use a 512 x 512 linear TGA from pack_signs.ps1")
            rgba=bytearray(data[len(header):])
            rgba[::4], rgba[2::4]=rgba[2::4],rgba[::4]
            raw_file=Path(temp)/'atlas.rgba'
            raw_file.write_bytes(rgba)
            extra=[str(raw_file)]
        subprocess.run([str(Path(exe).resolve()), 'render', str(path), *map(str, (
            width,ss,k,policy,view,wet,day,mask,car,exposure,flags,scene)),*extra], check=True)
        raw = path.read_bytes()
    h, stride = width * 9 // 16, width * 3
    assert len(raw) == stride * h
    lines = b''.join(b'\0'+raw[j:j+stride] for j in range(0,len(raw),stride))
    header = struct.pack('!2I5B',width,h,8,2,0,0,0)
    Path(output).write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR',header) + chunk(b'IDAT',zlib.compress(lines)) + chunk(b'IEND',b''))

if __name__ == '__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('output')
    parser.add_argument('--exe',default='.work/preview.exe')
    parser.add_argument('--atlas')
    parser.add_argument('--film',action='store_true',help='Night gallery only: offline lens effects and grade')
    for key,val in dict(width=1280,ss=2,k=2,policy=3,view=0,wet=1.,day=0.,mask=31,car=9.,exposure=1.,flags=255,scene=0).items():
        parser.add_argument('--'+key, type=type(val), default=val)
    render(**vars(parser.parse_args()))
