"""Precompute qualitative orbital dots and a filled density layer on the host.

The firmware only expands RGB565 runs into its existing 200x200 cache. Neither
the sampling nor the exponential/power calculations run on the ESP32.
"""
from pathlib import Path
import math

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'examples/esp-idf/03_esp-brookesia/components/brookesia_app_science/cloud_points.inc'
WIDTH = HEIGHT = 200
BG = (0xf1, 0xf7, 0xfb)
INK = (0x08, 0x7c, 0x75)


def density(orbital, x, y):
    r2 = x*x + y*y
    if r2 >= 1:
        return 0.0
    angular = [1, 3*y*y, 12*x*x*y*y, 5*y*y*(5*y*y-3*r2)**2][orbital]
    # A soft edge avoids a hard circular crop of the outer lobes. This remains
    # a qualitative angular-shape illustration, without radial nodes.
    return angular * math.exp(-4*r2) * (1-r2)**1.25


def points(orbital):
    seed = 173 + orbital

    def rand():
        nonlocal seed
        seed = (seed*1664525+1013904223) & 0xffffffff
        return (seed >> 8) / 16777216

    # Normalize acceptance per orbital so d/f have as many visible samples as s/p.
    peak = max(density(orbital, (x-99.5)/96, (y-99.5)/96)
               for y in range(HEIGHT) for x in range(WIDTH))
    pts = []
    for _ in range(100000):
        x, y = rand()*2-1, rand()*2-1
        if rand() > 0.8*density(orbital, x, y)/peak:
            continue
        pts.extend([100+int(x*96), 100+int(y*96)])
        if len(pts) == 1300:
            break
    assert len(pts) == 1300
    assert all(0 <= p < 199 for p in pts)  # each dot paints a 2x2 block
    return pts


def levels(orbital):
    values = [density(orbital, (x-99.5)/96, (y-99.5)/96)
              for y in range(HEIGHT) for x in range(WIDTH)]
    peak = max(values)
    # Lift the low-density shoulders so the complete lobe remains readable on
    # a small display. Keep the nodal gaps, and the same teal across all levels.
    return [round(15*(v/peak)**0.7) for v in values]


def encode_runs(values):
    runs = []
    start = 0
    while start < len(values):
        end = start+1
        while end < len(values) and values[end] == values[start] and end-start < 4095:
            end += 1
        runs.append((values[start] << 12) | (end-start))
        start = end
    restored = []
    for run in runs:
        restored.extend([run >> 12]*(run & 4095))
    assert restored == values
    return runs


def rgb565(rgb):
    r, g, b = rgb
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def generate():
    all_points = [points(orbital) for orbital in range(4)]
    all_levels = [levels(orbital) for orbital in range(4)]
    all_runs = [encode_runs(values) for values in all_levels]
    # Strong enough to fill the lobes, lighter than the superimposed dots.
    palette = [rgb565(tuple(round((bg*(255-alpha)+ink*alpha)/255)
                            for bg, ink in zip(BG, INK)))
               for alpha in (round(i*150/15) for i in range(16))]
    lines = ['// Generated qualitative orbital illustration; not a many-electron density model.',
             '// Density runs: high 4 bits = palette index, low 12 bits = pixel count.',
             'static constexpr uint8_t cloudPoints[4][1300] = {']
    lines += ['{'+','.join(map(str,pts))+'},' for pts in all_points]
    lines += ['};', 'static constexpr unsigned cloudCounts[4] = {650,650,650,650};',
              'static constexpr uint16_t cloudPalette[16] = {'+
              ','.join(f'0x{value:04x}' for value in palette)+'};']
    offsets = [0]
    for runs in all_runs:
        offsets.append(offsets[-1]+len(runs))
    lines += ['static constexpr unsigned cloudRunOffsets[5] = {'+','.join(map(str,offsets))+'};',
              'static constexpr uint16_t cloudDensityRuns[] = {']
    for runs in all_runs:
        for start in range(0,len(runs),20):
            lines.append(','.join(f'0x{value:04x}' for value in runs[start:start+20])+',')
    lines += ['};']
    OUT.write_text('\n'.join(lines)+'\n','utf-8')
    print('Precomputed points per orbital: 650; density bytes:', offsets[-1]*2+32+20)
    print('Fill coverage pixels:', [sum(v>0 for v in values) for values in all_levels])
    return all_points, all_levels, palette


if __name__ == '__main__':
    generate()
