#!/usr/bin/env python3
"""Every plug-in must have its own skin entry, and no two may look alike (same face+knob+trim+texture+art,
or accents closer than 2% hue on the same faceplate)."""
import json, os, re, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = open(os.path.join(root, 'shared', 'gui', 'Skins.cpp')).read()
rows = re.findall(r'\{ "(\w+)",\s*\{ F::(\w+),\s*K::(\w+),\s*T::(\w+),\s*X::(\w+),\s*A::(\w+),\s*([\d.]+)f,\s*([\d.]+)f \} \}', src)
folders = [p['folder'] for p in json.load(open(os.path.join(root, 'plugins.json')))['plugins']]
bad = 0
names = [r[0] for r in rows]
for f in folders:
    if f not in names: print('no skin for', f); bad += 1
combos = {}
for r in rows:
    key = r[1:6]
    if key in combos: print('same look:', r[0], 'and', combos[key]); bad += 1
    combos[key] = r[0]
for i, a in enumerate(rows):
    for b in rows[i + 1:]:
        if a[1] == b[1] and min(abs(float(a[6]) - float(b[6])), 1 - abs(float(a[6]) - float(b[6]))) < 0.02:
            print('same face and colour:', a[0], b[0]); bad += 1
print('%d skins, %d unique looks' % (len(rows), len(combos)))
sys.exit(1 if bad else 0)
