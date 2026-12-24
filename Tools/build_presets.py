#!/usr/bin/env python3
"""Compiles Tools/factory_presets.txt into Resources/Presets/factory.json, validating every value against ParameterTable."""
import json, math, re, sys, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
src = (root / 'Source/Parameters/ParameterTable.h').read_text()
P = {}
for m in re.finditer(r'X\((\w+),"(\w+)","([^"]*)",([^,]+),([^,]+),([^,]+),([^,]+),"([^"]*)",(\w+),(.+?),(\w+),"([^"]*)"\)', src):
    P[m[2]] = dict(lo=float(m[4].rstrip('f')), hi=float(m[5].rstrip('f')), type=m[9], mask=m[10], ch=m[12].split('|') if m[12] else [])
E = {}
for m in re.finditer(r'\{ "(\w+)", "[^"]*",\s*\{([^}]*)\}, \{([^}]*)\}, \{([^}]*)\}', (root / 'Source/Parameters/ParameterTable.cpp').read_text()):
    def md(s): a = [x.strip() for x in s.split(',')]; return float(a[1].rstrip('f')), float(a[2].rstrip('f')), a[3] == 'true'
    E[m[1]] = [md(m[i]) for i in (2, 3, 4)]
assert len(E) == 12 and len(P) > 70, (len(E), len(P))
AB = dict(ea='early', la='late', lo='low_decay', hi='high_decay', dp='damping', df='diffusion', dn='density', g='guitar', ic='in_lowcut', ih='in_highcut', ol='out_lowcut', oh='out_highcut', dk='duck', dr='duck_release', dv='drive', w='width', lf='low', hf='high', mr='mod_rate')
def norm(d, v, what):
    lo, hi, log = d; assert lo - 1e-6 <= v <= hi + 1e-6, f'{what}: {v} outside {lo}..{hi}'
    return round(math.log(v / lo) / math.log(hi / lo) if log else (v - lo) / (hi - lo), 5)
def extras(s, what):
    out = {}
    for t in re.findall(r'(\w+)=(.+?)(?=\s+\w+=|$)', s.strip()):
        k = AB.get(t[0], t[0]); d = P[k]; v = t[1].replace('_', ' ')
        if d['type'] == 'Choice': assert v in d['ch'], f'{what}: {k}={v} not in {d["ch"]}'; out[k] = v
        else: x = float(v); assert d['lo'] <= x <= d['hi'], f'{what}: {k}={x}'; out[k] = x
    return out
presets, cat, base, names, sig = [], '', {}, set(), {}
for ln in (root / 'Tools/factory_presets.txt').read_text().splitlines():
    if not ln.strip() or ln[0] == '#': continue
    if ln[0] == '@': a, _, b = ln[1:].partition('|'); cat = a.strip(); base = extras(b, cat); continue
    f = [x.strip() for x in ln.split(';')]; assert len(f) == 10, ln
    n, e = f[0], f[1]; assert n not in names, f'duplicate name {n}'; names.add(n); v = [float(x) for x in f[2:9]]
    p = dict(engine=e, decay=norm(E[e][0], v[0], n), predelay=v[1], mix=v[2], tone=v[3], mod=v[4], param1=norm(E[e][1], v[5], n), param2=norm(E[e][2], v[6], n)); p.update(base); p.update(extras(f[9], n))
    p = {k: x for k, x in p.items() if k in ('engine',) or k in P}
    s = json.dumps(p, sort_keys=True); assert s not in sig, f'{n} equals {sig[s]}'; sig[s] = n
    presets.append(dict(name=n, category=cat, params=p))
(root / 'Resources/Presets/factory.json').write_text(json.dumps(dict(format='firmament-bank', version=1, presets=presets), indent=0, separators=(',', ':')))
from collections import Counter
print(len(presets), 'presets'); print(dict(Counter(q['category'] for q in presets))); print(dict(Counter(q['params']['engine'] for q in presets)))
