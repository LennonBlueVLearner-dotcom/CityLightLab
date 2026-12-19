"""Paired hardware D3D11 pixel-shader microbenchmark for the CityLight exports.

Windows 10/11 x64, standard Python 3.10+. No UE runtime, display window or WARP.
Times include two world/normal loads and the receiver draw to an RGBA16F target.
They exclude resource uploads, shader compilation, scene visibility, geometry,
the emissive pass, readback and CPU-side light selection.
"""
import argparse
import ctypes as C
import functools
import json
import math
from pathlib import Path
import statistics
import struct
import sys
import time
import uuid
import zlib

ROOT = Path(__file__).resolve().parents[1] / 'Plugins/CityLight'
P, U, H = C.c_void_p, C.c_uint32, C.c_int32
u64 = C.c_uint64
RGBA32F, RGBA16F, RGBA8 = 2, 10, 28
HARDWARE = 1
TIMESTAMP, DISJOINT = 2, 3


class Desc1(C.Structure):
    _fields_ = [('description', C.c_wchar * 128), ('vendor', U), ('device', U),
                ('subsystem', U), ('revision', U), ('dedicated', C.c_size_t),
                ('system', C.c_size_t), ('shared', C.c_size_t), ('luid', u64), ('flags', U)]


class Subresource(C.Structure):
    _fields_ = [('data', P), ('pitch', U), ('slice', U)]


class Disjoint(C.Structure):
    _fields_ = [('frequency', u64), ('invalid', H)]


def method(obj, index, *args, ret=H):
    """Bind one inherited COM vtable entry with its explicit ABI."""
    address = C.cast(obj, C.POINTER(C.POINTER(P))).contents[index]
    return functools.partial(C.WINFUNCTYPE(ret, P, *args)(address), obj)


def check(hr, operation):
    if hr < 0:
        raise RuntimeError(f'{operation} failed (HRESULT 0x{hr & 0xffffffff:08x})')


def release(obj):
    if obj and obj.value:
        method(obj, 2, ret=U)()


def query_interface(obj, interface):
    iid = C.create_string_buffer(uuid.UUID(interface).bytes_le)
    out = P()
    check(method(obj, 0, P, P)(iid, C.byref(out)), 'QueryInterface')
    return out


def adapter_of(device):
    dx = query_interface(device, '54ec77fa-1377-44e6-8c32-88fd5f44c84c')  # IDXGIDevice
    adapter, adapter1 = P(), P()
    try:
        check(method(dx, 7, P)(C.byref(adapter)), 'GetAdapter')
        adapter1 = query_interface(adapter, '29038f61-3839-4626-91fd-086879011a05')
        desc = Desc1()
        check(method(adapter1, 10, P)(C.byref(desc)), 'GetDesc1')
        if (desc.flags & 2 or desc.vendor == 0x1414 or
                any(t in desc.description.lower() for t in ('warp', 'basic render', 'software'))):
            raise RuntimeError(f'Software, WARP or unverified Microsoft adapter refused: {desc.description}')
        return dict(name=desc.description, vendor=f'{desc.vendor:04x}', device=f'{desc.device:04x}',
                    dxgi_flags=desc.flags, driver_type='HARDWARE', warp=False)
    finally:
        release(adapter1)
        release(adapter)
        release(dx)


def blob_bytes(blob):
    return C.string_at(method(blob, 3, ret=P)(), method(blob, 4, ret=C.c_size_t)())


def compile_shader(code, profile):
    compiler = C.WinDLL('d3dcompiler_47.dll')
    compile_fn = compiler.D3DCompile
    compile_fn.argtypes = [P, C.c_size_t, P, P, P, P, P, U, U, P, P]
    compile_fn.restype = H
    src = code.encode('utf-8')
    blob, log = P(), P()
    try:
        hr = compile_fn(src, len(src), b'CityLight', None, None, b'main', profile.encode(),
                        1 << 15, 0, C.byref(blob), C.byref(log))  # Optimization level 3
        if log:
            print(blob_bytes(log).decode(errors='replace').rstrip('\0'), file=sys.stderr)
        check(hr, 'D3DCompile ' + profile)
        return blob_bytes(blob)
    finally:
        release(log)
        release(blob)


VS = """
float4 main(uint id : SV_VertexID) : SV_Position {
    float2 corner = float2((id << 1) & 2, id & 2);
    return float4(corner.x * 2 - 1, 1 - corner.y * 2, 0, 1);
}
"""


def receiver_ps(version, alt, k=2):
    shared = (ROOT / 'Source/CityLight/Public/CLShade.inl').read_text(encoding='utf-8-sig')
    shader_name = {2:'CityLight.ush',3:'CityLight3.ush',4:'CityLight4.ush'}[version]
    source = (ROOT / 'Shaders' / shader_name).read_text(encoding='utf-8-sig')
    if version == 3 and alt and 'CL_QUALITY' not in source:
        raise ValueError('V3 has no CL_QUALITY token for --alt')
    if version == 4 and 'WaterSampler' not in source:
        raise ValueError('V4 must sample Water using WaterSampler')
    source = source.replace('CL_SLOT_COUNT', str(k)).replace('CL_QUALITY', str(int(alt)))
    water = ('Texture2D Water : register(t5);\nSamplerState WaterSampler : register(s4);\n'
             if version == 4 else '')
    return """
#define Texture2DSampleLevel(t,s,u,l) t.SampleLevel(s,u,l)
Texture2D Table : register(t0);
Texture2D Posters : register(t1);
Texture2D Paving : register(t2);
Texture2D Fine : register(t3);
Texture2D<float4> Geometry : register(t4);
SamplerState TableSampler : register(s0);
SamplerState PostersSampler : register(s1);
SamplerState PavingSampler : register(s2);
SamplerState FineSampler : register(s3);
""" + water + """cbuffer View : register(b0) { float4 Camera; float4 Weather; }
float3 shade(float3 P, float3 N, float3 Eye, float2 Row, float3 Climate, float3 Cam) {
    struct CLFunctions {
""" + shared + """
    };
    CLFunctions f;
""" + source + """
}
float4 main(float4 xy : SV_Position) : SV_Target {
    int3 address = int3(int(xy.x)*2, int(xy.y), 0);
    float4 data = Geometry.Load(address);
    if (data.w < 0) discard;
    float3 normal = Geometry.Load(address + int3(1,0,0)).xyz;
    uint index = uint(data.w);
    float2 row = float2(index % 64, index / 64);
    return float4(shade(data.xyz, normal, Camera.xyz - data.xyz, row, Weather.xyz, Camera.xyz),1);
}
"""


def read_data(folder, name, n):
    p = folder / name
    data = p.read_bytes()
    if len(data) != n:
        raise ValueError(f'{p} needs {n} bytes, found {len(data)}')
    return data


def as_half(src):
    pack = struct.Struct('<4e').pack
    return b''.join(pack(*rgba) for rgba in struct.iter_unpack('<4f', src))


class Renderer:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.objects = []
        self.dev, self.ctx = P(), P()
        feature = U()
        create = C.WinDLL('d3d11.dll').D3D11CreateDevice
        create.argtypes = [P, U, P, U, P, U, U, P, P, P]
        create.restype = H
        check(create(None, HARDWARE, None, 0, None, 0, 7, C.byref(self.dev),
                     C.byref(feature), C.byref(self.ctx)), 'D3D11 hardware creation (no WARP fallback)')
        self.info = adapter_of(self.dev)
        self.info['feature_level'] = hex(feature.value)
        if feature.value < 0xb000:
            raise RuntimeError('D3D feature level 11_0 required')
        print('Adapter', self.info, flush=True)
        # ID3D11DeviceContext. Bind calls once, before the timestamp loops.
        ctx = self.ctx
        self.srvs = method(ctx, 8, U, U, P, ret=None)
        self.ps = method(ctx, 9, P, P, U, ret=None)
        self.draw = method(ctx, 13, U, U, ret=None)
        self.constants = method(ctx, 16, U, U, P, ret=None)
        self.begin = method(ctx, 27, P, ret=None)
        self.end = method(ctx, 28, P, ret=None)
        self.get = method(ctx, 29, P, P, U, U)
        self.flush = method(ctx, 111, ret=None)
        self.rt = self.texture(w, h, RGBA16F, bind=32)
        self.staging = self.texture(w, h, RGBA16F, bind=0)
        self.rtv = self.make(9, 'CreateRenderTargetView', (P, P), self.rt, None)
        method(ctx, 33, U, P, P, ret=None)(1, (P*1)(self.rtv), None)
        method(ctx, 44, U, P, ret=None)(1, (C.c_float*6)(0, 0, w, h, 0, 1))
        method(ctx, 24, U, ret=None)(4)  # triangle list
        vs = self.shader(12, VS, 'vs_5_0')
        method(ctx, 11, P, P, U, ret=None)(vs, None, 0)
        point, linear = self.sampler(0), self.sampler(0x15)
        method(ctx, 10, U, U, P, ret=None)(0, 4, (P*4)(point, linear, linear, linear))
        self.dis = self.query(DISJOINT)
        self.stamps = [self.query(TIMESTAMP) for _ in range(4)]

    def make(self, slot, name, types, *args):
        result = P()
        check(method(self.dev, slot, *types, P)(*args, C.byref(result)), name)
        self.objects.append(result)
        return result

    def texture(self, w, h, fmt, data=None, bind=8):
        # Immutable SRV, default render target, or staging readback.
        usage = 1 if data is not None else (0 if bind else 3)
        desc = (U*11)(w, h, 1, 1, fmt, 1, 0, usage, bind, 0 if bind else 0x20000, 0)
        init = None
        if data is not None:
            bpp = {RGBA16F:8, RGBA32F:16, RGBA8:4}[fmt]
            if len(data) != w*h*bpp:
                raise ValueError('Texture size mismatch')
            sub = Subresource(C.cast(C.c_char_p(data), P), w*bpp, len(data))
            init = C.byref(sub)
        return self.make(5, 'CreateTexture2D', (P, P), desc, init)

    def srv(self, w, h, fmt, data):
        tex = self.texture(w, h, fmt, data)
        return self.make(7, 'CreateShaderResourceView', (P, P), tex, None)

    def sampler(self, filt, wrap=False):
        uv = 1 if wrap else 3  # D3D11_TEXTURE_ADDRESS_WRAP / CLAMP
        desc = (U*13)(filt, uv, uv, 3, 0, 1, 1, 0, 0, 0, 0, 0, 0)  # mip 0
        return self.make(23, 'CreateSamplerState', (P,), desc)

    def shader(self, slot, src, profile):
        code = compile_shader(src, profile)
        return self.make(slot, 'CreateShader ' + profile, (P, C.c_size_t, P), code, len(code), None)

    def query(self, kind):
        return self.make(24, 'CreateQuery', (P,), (U*2)(kind, 0))

    def inputs(self, folder, version, alt, k=2, wet=1):
        camera = tuple(map(float, (folder/'eye.txt').read_text().split()))
        if len(camera) != 3 or not all(map(math.isfinite, camera)):
            raise ValueError('Expected three camera coordinates')
        pixels = read_data(folder, 'pixels.bin', self.w*self.h*32)
        count = 0
        for (i,) in struct.iter_unpack('<12xf16x', pixels):
            if i == -1:
                continue
            if not (0 <= i < 4096 and i.is_integer()):
                raise ValueError(f'Out-of-range or noninteger receiver index {i}')
            count += 1
        if not count:
            raise ValueError('No valid receiver pixels')
        constants = (C.c_float*8)(*camera, 0, 0, wet, 1, 0)
        sub = Subresource(C.cast(constants, P), 0, 0)
        cb = self.make(3, 'CreateBuffer', (P, P), (U*6)(32, 1, 4, 0, 0, 0), C.byref(sub))
        table = self.srv(1024,64,RGBA16F,as_half(read_data(folder,'table.bin',1024*64*16)))
        field = self.srv(35,17,RGBA16F,as_half(read_data(folder,'field.bin',35*17*16)))
        atlas = self.srv(512,512,RGBA8,read_data(folder,'atlas.bin',512*512*4))
        fine = self.srv(256,256,RGBA8,read_data(folder,'fine.bin',256*256*4)) if version == 3 else None
        geom = self.srv(self.w*2,self.h,RGBA32F,pixels)
        return dict(camera=camera, count=count, pixels_crc32=f'{zlib.crc32(pixels):08x}',
                    ps=self.shader(15,receiver_ps(version,alt,k),'ps_5_0'),
                    views=(P*5)(table,atlas,field,fine,geom), cb=(P*1)(cb))

    def water_pair(self, folder, k, wet):
        # Share the export, constant buffer and all resource bindings. Only the
        # pixel shader changes between draws. V3 does not sample the extra SRV.
        base = self.inputs(folder,3,False,k,wet)
        water = self.srv(256,256,RGBA8,read_data(folder,'water.bin',256*256*4))
        base['views'] = (P*6)(*base['views'],water)
        wrap = self.sampler(0x15,wrap=True)
        method(self.ctx,10,U,U,P,ret=None)(4,1,(P*1)(wrap))
        candidate = dict(base,ps=self.shader(15,receiver_ps(4,False,k),'ps_5_0'))
        return dict(v3=base,v4=candidate)

    def bind(self, data):
        self.ps(data['ps'], None, 0)
        self.srvs(0, len(data['views']), data['views'])
        self.constants(0, 1, data['cb'])

    def wait(self, query, data):
        deadline = time.monotonic() + 20
        while True:
            status = self.get(query, C.byref(data), C.sizeof(data), 1)  # DONOTFLUSH
            check(status, 'GetData')
            if not status:
                return data
            if time.monotonic() >= deadline:
                raise TimeoutError('GPU timestamp query stalled')
            time.sleep(.0002)

    def pair(self, cases, order, draws, prime):
        self.begin(self.dis)
        for j, name in enumerate(order):
            self.bind(cases[name])
            # Let both paths reach the active clock state after a query wait.
            # Identical untimed work before each timed block, never just one.
            for _ in range(prime):
                self.draw(3, 0)
            self.end(self.stamps[2*j])
            for _ in range(draws):
                self.draw(3, 0)
            self.end(self.stamps[2*j+1])
        self.end(self.dis)
        self.flush()
        info = self.wait(self.dis, Disjoint())
        stamps = [self.wait(q, u64()).value for q in self.stamps]
        if info.invalid or not info.frequency or any(stamps[j+1]<=stamps[j] for j in (0,2)):
            return None
        ms = {name:(stamps[2*i+1]-stamps[2*i])*1000.0/(draws*info.frequency)
              for i,name in enumerate(order)}
        return dict(order=list(order), frequency_hz=info.frequency, **ms)

    def readback(self, data):
        self.bind(data)
        method(self.ctx,50,P,P,ret=None)(self.rtv,(C.c_float*4)())
        self.draw(3, 0)
        method(self.ctx,47,P,P,ret=None)(self.staging,self.rt)
        mapped = Subresource()
        check(method(self.ctx,14,P,U,U,U,P)(self.staging,0,1,0,C.byref(mapped)), 'Map')
        try:
            return b''.join(C.string_at(mapped.data+y*mapped.pitch,self.w*8) for y in range(self.h))
        finally:
            method(self.ctx,15,P,U,ret=None)(self.staging,0)

    def close(self):
        method(self.ctx,110,ret=None)()  # ClearState
        self.flush()
        for obj in reversed(self.objects):
            release(obj)
        release(self.ctx)
        release(self.dev)


def srgb(x):
    if not math.isfinite(x):
        raise ValueError('GPU output contains NaN or Inf')
    x = min(max(x,0.0),1.0)
    return round(255*(12.92*x if x <= .0031308 else 1.055*x**(1/2.4)-.055))


def save_image(stem, pixels, w, h, expected, raw):
    def chunk(tag, data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    rows = bytearray()
    hits = 0
    for i,(r,g,b,a) in enumerate(struct.iter_unpack('<4e',pixels)):
        if i%w == 0:
            rows.append(0)
        if a == 1:
            hits += 1
            rows.extend((srgb(r),srgb(g),srgb(b),255))
        elif a == 0:
            rows.extend((0,0,0,0))
        else:
            raise ValueError('Unexpected render target alpha')
    if hits != expected:
        raise ValueError(f'GPU shaded {hits} pixels, CPU expected {expected}')
    header = struct.pack('>2I5B',w,h,8,6,0,0,0)
    Path(str(stem)+'.png').write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR',header) +
        chunk(b'sRGB',b'\0') + chunk(b'IDAT',zlib.compress(rows)) + chunk(b'IEND',b''))
    if raw:
        Path(str(stem)+'.rgba16f').write_bytes(pixels)


def stats(t):
    def percentile(p):
        x = (len(t)-1)*p
        low = math.floor(x)
        return t[low]+(x-low)*(t[math.ceil(x)]-t[low])
    t = sorted(t)
    return dict(min=t[0],p10=percentile(.1),median=statistics.median(t),mean=statistics.mean(t),
                p90=percentile(.9),p95=percentile(.95),max=t[-1])


def main():
    if sys.platform != 'win32':
        raise SystemExit('Windows D3D11 hardware required')
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--v2', type=Path, required=True, help='Baseline input folder (V3 data if --reference)')
    p.add_argument('--v3', type=Path, required=True, help='Candidate V3 input folder')
    p.add_argument('--width', type=int, default=960)
    p.add_argument('--k',type=int,choices=(1,2,4),default=2)
    p.add_argument('--height', type=int, default=540)
    p.add_argument('--output', type=Path, required=True, help='JSON path, PNG readbacks saved beside it')
    p.add_argument('--alt', action='store_true', help='Use CL_QUALITY=1 for the V3 candidate')
    p.add_argument('--reference', action='store_true',
                   help='Use V3 CL_QUALITY=1 for the baseline slot --v2 (requires its own fine.bin)')
    p.add_argument('--water', action='store_true',
                   help='Compare V3 and V4 at CL_QUALITY=0. Set --v2 and --v3 to the same V3 export with water.bin')
    p.add_argument('--wet', type=float, default=1, help='Climate.y for both shaders, from 0 to 1 (default 1)')
    p.add_argument('--raw', action='store_true', help='Also save linear RGBA16F little-endian readbacks')
    p.add_argument('--pairs', type=int, default=32)
    p.add_argument('--warmup', type=int, default=8, help='Warm-up pairs excluded from statistics')
    p.add_argument('--draws', type=int, default=12, help='Draws per timed block')
    p.add_argument('--prime', type=int, default=64, help='Untimed draws before EACH timed block')
    cfg = p.parse_args()
    if not 0 <= cfg.wet <= 1:
        p.error('--wet must be between 0 and 1')
    if cfg.water and (cfg.alt or cfg.reference):
        p.error('--water uses CL_QUALITY=0 for both shaders and cannot use --alt or --reference')
    if cfg.water and cfg.v2.resolve() != cfg.v3.resolve():
        p.error('--water requires the same V3 export folder for --v2 and --v3')
    if not (1<=cfg.width<=8192 and 1<=cfg.height<=16384 and cfg.pairs>0 and cfg.warmup>=0 and cfg.draws>0):
        p.error('Invalid dimensions, warmup, pairs or draws')
    cfg.output.parent.mkdir(exist_ok=True, parents=True)
    gpu = Renderer(cfg.width,cfg.height)
    try:
        # Keep the legacy V2/V3 labels and filenames for --reference.
        if cfg.water:
            names = dict(v3='V3 CL_QUALITY=0',v4='V4 CL_QUALITY=0')
        else:
            names = dict(v2='V3 CL_QUALITY=1' if cfg.reference else 'V2',
                         v3=f'V3 CL_QUALITY={int(cfg.alt)}')
        baseline,candidate = names
        print('Shader slots',names,flush=True)
        if cfg.water:
            cases = gpu.water_pair(cfg.v3,cfg.k,cfg.wet)
        else:
            cases = dict(v2=gpu.inputs(cfg.v2,3 if cfg.reference else 2,cfg.reference,cfg.k,cfg.wet),
                         v3=gpu.inputs(cfg.v3,3,cfg.alt,cfg.k,cfg.wet))
        if cases[baseline]['camera'] != cases[candidate]['camera']:
            raise ValueError('Mismatched camera positions')
        counts = {key:v['count'] for key,v in cases.items()}
        signatures = {key:v['pixels_crc32'] for key,v in cases.items()}
        if counts[baseline] != counts[candidate]:
            print('Warning: different receiver coverage',counts,file=sys.stderr)
        elif signatures[baseline] != signatures[candidate]:
            print('Warning: pixels.bin differs (world position, normal, coverage or row)',file=sys.stderr)
        report = dict(adapter=gpu.info,width=cfg.width,height=cfg.height,k=cfg.k,climate=[0,cfg.wet,1],
                      camera=cases[baseline]['camera'],receiver_pixels=counts,v3_quality=int(cfg.alt),
                      shader_slots=names,pixels_crc32=signatures,
                      warmup_pairs=cfg.warmup,draws_per_block=cfg.draws,prime_draws_per_block=cfg.prime,
                      scope='D3D11 receiver draw, two geometry loads, RGBA16F target, no UE frame time')
        if cfg.water:
            report['v4_quality'] = 0
        samples = []
        rejected = valid = 0
        while len(samples) < cfg.pairs:
            order = (baseline,candidate) if valid%2 == 0 else (candidate,baseline)
            sample = gpu.pair(cases,order,cfg.draws,cfg.prime)
            if sample is None:
                rejected += 1
                if rejected > 16:
                    raise RuntimeError('Too many invalid/disjoint timestamp windows')
                continue
            if valid >= cfg.warmup:
                samples.append(sample)
            valid += 1
        report['invalid_or_disjoint_pairs'] = rejected
        report['ms_per_draw'] = {key:stats([s[key] for s in samples]) for key in cases}
        ratio = f'paired_ratio_{candidate}_over_{baseline}'
        report[ratio] = stats([s[candidate]/s[baseline] for s in samples])
        report['order_median_ms']={name:{pos:statistics.median(s[name] for s in samples if s['order'][i]==name)
                                      for i,pos in enumerate(['first','second'])} for name in cases} if len(samples)>1 else {}
        print('Median by order',report['order_median_ms'])
        report['samples_ms'] = samples
        for key,data in cases.items():
            stem = cfg.output.with_name(cfg.output.stem+'-'+key)
            save_image(stem,gpu.readback(data),cfg.width,cfg.height,data['count'],cfg.raw)
        cfg.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
        print('GPU ms/draw',report['ms_per_draw'])
        print(f'{candidate.upper()}/{baseline.upper()} paired median',report[ratio]['median'],'discarded pairs',rejected)
    finally:
        gpu.close()


if __name__=='__main__':
    main()
