"""Audit the 12 s Night movie for abrupt local changes, using Python and ffmpeg.

Examples (frame numbers are zero based):
    python Tools/night_video_check.py
    python Tools/night_video_check.py before.mp4 after.mp4 --output changes.json

Use the same shot timings and framing for comparisons. Results are candidates
for visual inspection. A sudden occlusion can also pass these tests.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FPS, SHOT, COUNT = 24, 72, 288
CELL, W, H = 8, 160, 90
SIZE = W * H
CHANNELS = ("Y", "Cb", "Cr")
MIN_CHANGE = 10
# Minimum support (8x8 cells, sum of residual code values).
SUPPORT = {"step": (6, 140), "pulse": (4, 80)}


def find_ffmpeg():
    local = ROOT / ".work/encoder/imageio_ffmpeg/binaries"
    return shutil.which("ffmpeg") or next(local.glob("ffmpeg-*.exe"), "ffmpeg")


def decode(ffmpeg, path):
    # One planar YUV444 frame contains three vertically stacked images. Min/max
    # on each 3x3 neighbourhood bounds changes explainable by small translations.
    vf = (f"scale={W}:{H}:flags=area:out_range=full,format=yuv444p,split=3[a][b][c];"
          "[b]erosion[lo];[c]dilation[hi];[a][lo][hi]vstack=inputs=3")
    cmd = [str(ffmpeg), "-nostdin", "-hide_banner", "-nostats", "-i", str(path),
           "-map", "0:v:0", "-an", "-vf", vf, "-frames:v", str(COUNT+1),
           "-fps_mode", "passthrough", "-pix_fmt", "yuv444p", "-f", "rawvideo", "-"]
    proc = subprocess.run(cmd, capture_output=True)
    log = proc.stderr.decode(errors="replace")
    if proc.returncode:
        raise RuntimeError(log[-1500:])
    stream = next((s for s in log.splitlines() if "Video:" in s), "")
    n, rem = divmod(len(proc.stdout), 9*SIZE)
    if (n != COUNT or rem or not re.search(r"\b1280x720\b", stream) or
            not re.search(r"\b24(?:\.0+)? fps\b", stream)):
        raise ValueError(f"{path}: expected 1280x720, 24 fps, 288 frames. "
                         f"Decoded {n} (limit {COUNT+1}). {stream.strip()}")
    # planes[frame][channel] = (original, erosion, dilation)
    data = proc.stdout
    def plane(start):
        return tuple(data[j:j+SIZE] for j in range(start, start+3*SIZE, SIZE))
    return [[plane(i+3*SIZE*c) for c in range(3)] for i in range(0, len(data), 9*SIZE)]


def transition(a, b):
    """Signed lower bound on the change beyond both spatial envelopes."""
    old, old_min, old_max = a
    new, new_min, new_max = b
    hits = {}
    for i, value in enumerate(new):
        if value >= old_max[i] + MIN_CHANGE:
            delta = min(value-old_max[i], new_min[i]-old[i])
            if delta >= MIN_CHANGE:
                hits[i] = delta
        elif value <= old_min[i] - MIN_CHANGE:
            delta = min(old_min[i]-value, old[i]-new_max[i])
            if delta >= MIN_CHANGE:
                hits[i] = -delta
    return hits


def components(hits):
    """Connected cells of one sign. Never join across opposite image edges."""
    while hits:
        seed, value = hits.popitem()
        cells = [seed]
        mass = abs(value)
        for i in cells:
            x, y = i % W, i // W
            for v in range(max(y-1, 0), min(y+2, H)):
                for u in range(max(x-1, 0), min(x+2, W)):
                    j = u+W*v
                    if hits.get(j, 0)*value > 0:
                        cells.append(j)
                        mass += abs(hits.pop(j))
        yield cells, mass


def measure(planes, t, c, cells, kind):
    def avg(k):
        image = planes[k][c][0]
        return sum(image[i] for i in cells)/len(cells)

    old, new = avg(t-1), avg(t)
    left, right = t//SHOT*SHOT, t//SHOT*SHOT+SHOT-1
    # A step stands out over the local drift on both sides. For a pulse the
    # following frame should return close to the previous level instead.
    if kind == "pulse":
        drift = abs(avg(t+1)-old)
    else:
        before = abs(old-avg(t-2)) if t-1 > left else 0
        after = abs(avg(t+1)-new) if t < right else 0
        drift = max(before, after)
    return dict(before=round(old, 2), change=round(new-old, 2), drift=round(drift, 2))


def moving(planes, t, c, cells):
    """Reject an advancing edge that repeats one frame earlier/later nearby."""
    old, new = planes[t-1][c][0], planes[t][c][0]
    points = [(i%W, i//W, old[i], new[i]) for i in cells]
    for k in (t-1, t+1):
        if not (t//SHOT*SHOT < k < t//SHOT*SHOT+SHOT):
            continue
        a, b = planes[k-1][c][0], planes[k][c][0]
        for dy in range(-4, 5):
            for dx in range(-4, 5):
                if not (dx or dy):
                    continue
                matched = 0
                for x, y, u, v in points:
                    if 0 <= x+dx < W and 0 <= y+dy < H:
                        j = (y+dy)*W+x+dx
                        if abs(a[j]-u)+abs(b[j]-v) <= max(7, abs(u-v)*.35):
                            matched += 1
                if matched >= len(points)*.75:
                    return True
    return False


def collect(planes, t, c, hits, kind):
    count_limit, mass_limit = SUPPORT[kind]
    for cells, mass in components(hits):
        if len(cells) < count_limit or mass < mass_limit:
            continue
        xs, ys = [i % W for i in cells], [i // W for i in cells]
        if min(xs) == max(xs) or min(ys) == max(ys):
            continue  # thin moving text and luminous edges frequently alias
        box = [p*CELL for p in (min(xs), min(ys), max(xs)+1, max(ys)+1)]
        values = measure(planes, t, c, cells, kind)
        if abs(values["change"]) < 2*values["drift"] or moving(planes, t, c, cells):
            continue
        yield dict(frame=t, seconds=round(t/FPS, 4), shot=1+t//SHOT,
                   kind=kind, channel=CHANNELS[c], box=box, cells=len(cells),
                   mass=mass, **values, _pixels=set(cells))


def candidates(planes):
    for start in range(0, COUNT, SHOT):
        # Entirely separate shot windows. No pair, triplet or drift estimation
        # touches both sides of the cuts at 72, 144 and 216.
        for c in range(3):
            previous = {}
            for t in range(start+1, start+SHOT):
                current = transition(planes[t-1][c], planes[t][c])
                # Detect isolated reversals before testing one-way steps. Use
                # the weaker edge and do not count the recovery as a second pop.
                pulse = {}
                for i, d in list(previous.items()):
                    back = current.get(i, 0)
                    if d*back < 0:
                        pulse[i] = min(abs(d), abs(back)) * (1 if d > 0 else -1)
                        del previous[i], current[i]
                yield from collect(planes, t-1, c, pulse, "pulse")
                yield from collect(planes, t-1, c, previous, "step")
                previous = current
            yield from collect(planes, start+SHOT-1, c, previous, "step")


def audit(planes, path):
    # Keep the strongest channel if the same region was flagged several times.
    retained = []
    for event in sorted(candidates(planes), key=lambda e: -e["mass"]):
        if any(other["frame"] == event["frame"] and other["kind"] == event["kind"]
               and len(other["_pixels"] & event["_pixels"]) * 2 >=
                   min(other["cells"], event["cells"]) for other in retained):
            continue
        retained.append(event)
    return dict(file=str(path), regions=len(retained),
                flagged_frames=len({e["frame"] for e in retained}),
                counts={kind: sum(e["kind"] == kind for e in retained) for kind in SUPPORT},
                total_mass=sum(e["mass"] for e in retained), events=retained)


def print_report(result, top):
    print(f'{result["file"]}: {result["flagged_frames"]} flagged frames, '
          f'{result["regions"]} regions, {result["counts"]}, total mass {result["total_mass"]}')
    heading = "frame  time    type    plane  box [left,top,right,bottom)   cells    delta    mass"
    if result["events"] and "second" in result["events"][0]:
        heading += "   same cells in second clip"
    print(heading)
    for e in result["events"][:top]:
        follow = e.get("second")
        compare = f'   delta {follow["change"]:+.1f}' if follow else ""
        print(f'{e["frame"]:4}  {e["seconds"]:6.3f}   {e["kind"]:5}   {e["channel"]:2}   '
              f'{str(e["box"]):27} {e["cells"]:5}  {e["change"]:+7.1f}  {e["mass"]:6}{compare}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path, nargs="?", default=ROOT/"Results/Night/Night.mp4")
    parser.add_argument("second", type=Path, nargs="?")
    parser.add_argument("--ffmpeg", default=find_ffmpeg())
    parser.add_argument("--output", type=Path, help="JSON report containing every retained candidate")
    parser.add_argument("--top", type=int, default=15, help="limit printed rows per clip")
    args = parser.parse_args()
    if args.output and any(path and args.output.resolve() == path.resolve()
                           for path in (args.first, args.second)):
        parser.error("Use a report path distinct from the source videos.")
    reports = []
    for path in (args.first, args.second):
        if path is None:
            continue
        frames = decode(args.ffmpeg, path)
        if reports:
            for event in reports[0]["events"]:
                event["second"] = measure(frames, event["frame"], CHANNELS.index(event["channel"]),
                                          event["_pixels"], event["kind"])
        reports.append(audit(frames, path))
        del frames
    for report in reports:
        for event in report["events"]:
            del event["_pixels"]
        print_report(report, args.top)
    if args.output:
        data = dict(frame_origin=0, fps=FPS, frames=COUNT, cuts=list(range(SHOT, COUNT, SHOT)),
                    box="source pixels, excl. right/bottom", cell_size=CELL,
                    units="full-range 8-bit Y/Cb/Cr; mass sums absolute envelope residuals",
                    min_change=MIN_CHANGE, min_cells_and_mass=SUPPORT,
                    min_change_to_drift=2, motion_search_pixels=32,
                    interpretation="Review candidates only. Fast occlusion may trigger detections. "
                                   "Small, textured or gradual changes may be missed.",
                    clips=reports)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(data, ensure_ascii=False, indent=2)+"\n", encoding="utf8")


if __name__ == "__main__":
    main()
