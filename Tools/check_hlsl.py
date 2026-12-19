"""Windows smoke test for actual custom node contents. No GPU or Unreal install required."""
import ctypes as C
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1] / 'Plugins/CityLight'
shared = (ROOT / 'Source/CityLight/Public/CLShade.inl').read_text(encoding='utf-8')
body = (ROOT / 'Shaders/CityLight.ush').read_text(encoding='utf-8')
if sys.platform != 'win32':
    raise SystemExit("This check requires Windows with d3dcompiler_47.dll.")
compiler = C.WinDLL('d3dcompiler_47.dll')
ptr = C.c_void_p
char = C.c_char_p
uint = C.c_uint
compile_shader = compiler.D3DCompile
compile_shader.argtypes = [char, C.c_size_t, char, ptr, ptr, char, char, uint, uint, ptr, ptr]
compile_shader.restype = C.c_long
dis = compiler.D3DDisassemble
dis.argtypes = [ptr, C.c_size_t, uint, char, ptr]
dis.restype = C.c_long

def get(blob):
    vt = C.cast(blob, C.POINTER(C.POINTER(ptr))).contents
    address = C.WINFUNCTYPE(ptr, ptr)(vt[3])(blob)
    size = C.WINFUNCTYPE(C.c_size_t, ptr)(vt[4])(blob)
    return address, size

variants = [(name,n) for name in ['V2','V3-full','V3-fast'] for n in (0,1,2,4)]
variants.extend(('V4-fast',n) for n in (1,2,4))
variants.append(('V5-glow',0))
for variant,k in variants:
    water = variant=='V4-fast'
    filename = 'CityLight4.ush' if water else 'CityLight3.ush'
    if variant=='V5-glow': filename='CityLight5.ush'
    src=body if variant=='V2' else (ROOT/'Shaders'/filename).read_text(encoding='utf-8')
    src=src.replace('CL_QUALITY', str(int(variant=='V3-full')))
    extra = 'Texture2D Water;\nSamplerState WaterSampler;\n' if water else ''
    shader = ("""
#define Texture2DSampleLevel(t,s,u,l) t.SampleLevel(s,u,l)
Texture2D Table;
SamplerState TableSampler;
Texture2D Posters;
SamplerState PostersSampler;
Texture2D Paving;
SamplerState PavingSampler;
Texture2D Fine;
SamplerState FineSampler;
""" + extra + """float3 main(float3 P:TEXCOORD0,float3 N:TEXCOORD1,float3 Eye:TEXCOORD2,
    float2 Row:TEXCOORD3,float3 Climate:TEXCOORD4,float3 Cam:TEXCOORD5):SV_Target {
    struct CLFunctions {
""" + shared + """
    };
    CLFunctions f;
""" + src.replace('CL_SLOT_COUNT', str(k)) + '\n}').encode()
    out, errors = ptr(), ptr()
    result = compile_shader(shader, len(shader), b'CL', None, None, b'main', b'ps_5_0',
                            1 << 15, 0, C.byref(out), C.byref(errors))
    if errors:
        print(C.string_at(*get(errors)).decode(errors="replace"))
    if result:
        raise SystemExit('HLSL compile failed')
    blob = ptr()
    if dis(*get(out), 0, None, C.byref(blob)):
        raise SystemExit('Disassembly failed')
    asm = C.string_at(*get(blob)).decode()
    if water and 'WaterSampler' not in asm:
        raise SystemExit(f'V4-fast K={k} did not compile a water sample')
    samples = sum(line.strip().startswith('sample_l') for line in asm.splitlines())
    stats = next((x.strip('/ ') for x in asm.splitlines() if 'instruction slots' in x), '')
    print(f'{variant} ps_5_0 / K={k}, {get(out)[1]} bytes, {samples} sample_l; {stats}')
    if variant=='V2': assert samples == (3 if k == 0 else 4 + 3*k)
    else: assert samples>0
