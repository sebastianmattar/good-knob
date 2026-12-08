"""Draws Good Knob's app icon: the stage tabs as a stepped rail over the knob, in the window's
colours. Usage: make_icon.py icon.svg, then rsvg-convert -w 1024 -h 1024 icon.svg -o icon-1024.png"""
import math, sys
milk, ink = "#eeebe3", "#16171a"
hues = ["#e2702a", "#f0c232", "#4c9844", "#17979a", "#2a4bb0"]
def pt(cx, cy, r, deg):
    a = math.radians(deg); return cx + r * math.sin(a), cy - r * math.cos(a)
def arc(cx, cy, r, a0, a1):
    x0, y0 = pt(cx, cy, r, a0); x1, y1 = pt(cx, cy, r, a1)
    large = 1 if (a1 - a0) > 180 else 0
    return f"M {x0:.1f} {y0:.1f} A {r} {r} 0 {large} 1 {x1:.1f} {y1:.1f}"
def tab(x, bottom, w, h, fill, shoulder=34, rad=16):
    # flush left edge, sloped right shoulder, rounded top corners
    top = bottom - h
    return (f'<path d="M {x} {bottom} L {x} {top + rad} Q {x} {top} {x + rad} {top} '
            f'L {x + w - shoulder - rad * 0.5:.1f} {top} Q {x + w - shoulder + 4:.1f} {top} {x + w - shoulder + 8:.1f} {top + 10} '
            f'L {x + w} {bottom} Z" fill="{fill}"/>')
cx, cy, r, value = 512, 612, 232, 0.62
a0, a1 = 225, 225 + 270
av = a0 + value * 270
parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">',
         f'<rect x="100" y="100" width="824" height="824" rx="185" fill="{milk}"/>']
# the tab rail: five stage tabs stepped up toward Character, resting on one ink rule
widths, heights, gap, x = [118, 128, 150, 128, 118], [62, 76, 96, 76, 62], 10, 0
total = sum(widths) + gap * 4; x = 512 - total / 2; bottom = 318
for w, h, c in zip(widths, heights, hues):
    parts.append(tab(x, bottom, w, h, c)); x += w + gap
parts.append(f'<rect x="{512 - total / 2}" y="{bottom}" width="{total}" height="10" fill="{ink}"/>')
# the knob: track, value arc, white cap, pointer (as the window draws it)
th = 62
parts.append(f'<path d="{arc(cx, cy, r, a0, a1)}" stroke="{ink}" stroke-opacity="0.14" stroke-width="{th}" fill="none"/>')
parts.append(f'<path d="{arc(cx, cy, r, a0, av)}" stroke="{ink}" stroke-width="{th}" fill="none"/>')
cr = 152
parts.append(f'<circle cx="{cx}" cy="{cy}" r="{cr}" fill="#ffffff" stroke="{ink}" stroke-width="14"/>')
px0, py0 = pt(cx, cy, cr * 0.38, av); px1, py1 = pt(cx, cy, cr * 0.82, av)
parts.append(f'<line x1="{px0:.1f}" y1="{py0:.1f}" x2="{px1:.1f}" y2="{py1:.1f}" stroke="{ink}" stroke-width="40" stroke-linecap="round"/>')
parts.append("</svg>")
open(sys.argv[1], "w").write("\n".join(parts))
