"""Isolate selected ad reflections on paving in raw D3D11 RGBA16F output.

Each scene uses one cached export. The second draw replaces only e.rgb of
ad slots, retaining e.w, the light selection, geometry, diffuse field and
visibility. Both versions use the same GPU-generated V4 water classes.
This check does not time draws or measure the diffuse light from the ads.
"""
import argparse
import csv
import math
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

import gpu_time as gpu


# name, scene, view, active slots, wetness
CASES = [('street', 0, 5, 2, w) for w in (0, .6, 1)] + [
    ('tilted', 3, 8, 2, 1), ('four', 6, 8, 4, 1)]
WIDTH, HEIGHT = 640, 360


def without_ads(renderer, folder, k):
    # Edit the exact half-float representation that the normal harness uploads.
    table = bytearray(gpu.as_half(gpu.read_data(folder, 'table.bin', 1024*64*16)))
    slots = 0
    for row in range(0, len(table), 16*8):
        for j in range(k):
            offset = row + (4+3*j)*8
            if struct.unpack_from('<e', table, offset+6)[0] < 0:
                table[offset:offset+6] = bytes(6)
                slots += 1
    if not slots:
        raise ValueError('No e.w < 0 ad tags in cached table. Rebuild the V4 exporter.')
    return renderer.srv(1024, 64, gpu.RGBA16F, bytes(table)), slots


def water_classes(renderer, case, k):
    # Branch on coverage BEFORE writing a half float. Tiny positive values
    # could round down to zero if coverage itself were the readback channel.
    source = gpu.receiver_ps(4, False, k)
    end = 'return f.compressCL(f.haze(colorCL,P-Cam,day),Climate.z);'
    if source.count(end) != 1:
        raise ValueError('Unexpected V4 return expression for the coverage diagnostic')
    source = source.replace(end, 'return float3(paved?1:0,coverCL>0?1:0,coverCL==1?1:0);')
    shader = renderer.shader(15, source, 'ps_5_0')
    data = renderer.readback(dict(case, ps=shader))
    classes = bytearray()
    count = 0
    for paved, wet, full, alpha in struct.iter_unpack('<4e', data):
        count += int(alpha)
        classes.append(int(1+wet+full) if paved else 0)
    if count != case['count']:
        raise ValueError('Diagnostic pass did not cover the exported receivers')
    return classes


def compare(renderer, case, muted, classes):
    # All SRVs except the table, plus the shader and constant buffer, stay bound
    # to the same resources. Compare raw bytes without PNG or sRGB conversion.
    views = case['views']
    alternate = (gpu.P*len(views))(muted, *views[1:])
    lit = renderer.readback(case)
    dark = renderer.readback(dict(case, views=alternate))
    changed = [0]*4
    dry_max = 0.
    for i, group in enumerate(classes):
        if not group:
            continue
        offset = 8*i
        a, b = lit[offset:offset+8], dark[offset:offset+8]
        if a[6:] != b'\x00\x3c' or b[6:] != a[6:]:  # alpha = 1 in binary16
            raise ValueError('Receiver coverage changed between draws')
        if a == b:
            continue
        changed[group] += 1
        if group == 1:
            aa = struct.unpack_from('<3e', a)
            bb = struct.unpack_from('<3e', b)
            if not all(map(math.isfinite, aa+bb)):
                raise ValueError('Non-finite output')
            dry_max = max(dry_max, *(abs(x-y) for x, y in zip(aa, bb)))
    return dict(dry_changed=changed[1], dry_max=dry_max,
                wet_changed=changed[2]+changed[3], full_changed=changed[3])


def measure(renderer, exe, name, scene, view, k, wet):
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        subprocess.run([exe, 'gpu', '.', str(WIDTH), str(view), str(scene), '127', str(k), str(wet)],
                       cwd=folder, check=True)
        cases = renderer.water_pair(folder, k, wet)
        muted, slots = without_ads(renderer, folder, k)
        field_crc = zlib.crc32((folder/'field.bin').read_bytes())
    classes = water_classes(renderer, cases['v4'], k)
    dry, edge, full = (classes.count(i) for i in (1, 2, 3))
    row = dict(scene=name, view=view, k=k, wet=wet, width=WIDTH, height=HEIGHT,
               pixels_crc32=cases['v4']['pixels_crc32'], field_crc32=f'{field_crc:08x}',
               ad_slots=slots, paved_pixels=dry+edge+full, dry_pixels=dry,
               wet_pixels=edge+full, full_pixels=full)
    for version, case in cases.items():
        result = compare(renderer, case, muted, classes)
        row.update({f'{version}_{key}': value for key, value in result.items()})
    print(name, wet, 'dry changed V3/V4', row['v3_dry_changed'], row['v4_dry_changed'],
          'of', dry, 'V4 wet changed', row['v4_wet_changed'], 'of', edge+full, flush=True)
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, default=Path('.work/preview.exe'))
    parser.add_argument('--night', action='store_true', help='Check the two main Night district views')
    parser.add_argument('--output', type=Path, default=Path('.work/retest/V4/gpu_check.csv'))
    args = parser.parse_args()
    renderer = gpu.Renderer(WIDTH, HEIGHT)
    try:
        scenes = [('night',7,view,2,w) for view in (14,15) for w in (0,.65,1)] if args.night else CASES
        rows = [measure(renderer, args.exe.resolve(), *case) for case in scenes]
    finally:
        renderer.close()
    args.output.parent.mkdir(exist_ok=True, parents=True)
    with args.output.open('w', newline='', encoding='utf-8') as out:
        writer = csv.DictWriter(out, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    for row in rows:
        if row['v4_dry_changed'] or not row['v3_dry_changed']:
            raise SystemExit(f"Dry-pavement check failed for {row['scene']} at wet={row['wet']}")
        if row['wet'] == 0 and row['wet_pixels']:
            raise SystemExit('Zero wetness produced nonzero water coverage')
        if row['wet'] > 0 and not row['v4_full_changed']:
            raise SystemExit(f"Missing wet positive control for {row['scene']} at wet={row['wet']}")


if __name__ == '__main__':
    main()
