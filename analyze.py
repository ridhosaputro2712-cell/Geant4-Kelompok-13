#!/usr/bin/env python3
"""Validate and analyze actual Geant4 CSV output. Uses only Python standard library."""
import argparse
import csv
import math
import statistics as st
from pathlib import Path
from html import escape

N = 40
DZ = 0.5
X0 = 0.5612
EC = 7.43
ENERGY = 1000.0
FIELDS = ('edep_MeV', 'electron_births', 'positron_births', 'photon_births')
LABELS = ('Energy deposition', 'Electrons', 'Positrons', 'Photons')
COLORS = ('#203e73', '#1976b6', '#d34c52', '#23835b')

def load(path):
    with path.open(newline='') as f:
        return list(csv.DictReader(f))

def values(row):
    v = (float(row[FIELDS[0]]), *(int(row[k]) for k in FIELDS[1:]))
    if any(not math.isfinite(x) or x < 0 for x in v):
        raise ValueError(f'Invalid score: {row}')
    return v

def stats(v):
    return st.mean(v), st.stdev(v)/math.sqrt(len(v)) if len(v)>1 else 0.0

def num(x):
    return f'{x:.10g}'

def plot_svg(path, rows, tmax, n):
    W,H = 1000,720
    a = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
         '<rect width="100%" height="100%" fill="white"/>',
         '<g font-family="Arial,sans-serif" fill="#192a3b">',
         '<text x="60" y="42" font-size="25" font-weight="bold">Electromagnetic shower in lead</text>',
         f'<text x="60" y="67" font-size="14">1 GeV electron · 20 cm Pb · 40 layers · {n} events · mean per primary ± SEM</text>']
    def panel(y, indexes, ylabel, title):
        l,r,t,b = 115, 950, y+43, y+235
        yrange = max((row[1+2*i]+row[2+2*i] for row in rows for i in indexes),default=1)
        ymax = max(yrange*1.10,1e-9)
        def xp(z): return l + z/(N*DZ)*(r-l)
        def yp(v): return b-v/ymax*(b-t)
        a.append(f'<text x="{l}" y="{y+21}" font-size="18" font-weight="bold">{escape(title)}</text>')
        for j in range(5):
            v=ymax*j/4; yy=yp(v)
            a.append(f'<path d="M {l} {yy} H {r}" stroke="#e1e6ed"/>')
            a.append(f'<text x="{l-10}" y="{yy+4}" text-anchor="end" font-size="12">{v:.3g}</text>')
        for z in range(0,21,2):
            xx=xp(z)
            a.append(f'<path d="M {xx} {b} v 5" stroke="#526274"/>')
            a.append(f'<text x="{xx}" y="{b+20}" text-anchor="middle" font-size="12">{z}</text>')
        a.append(f'<path d="M {l} {t} V {b} H {r}" fill="none" stroke="#526274"/>')
        a.append(f'<text x="30" y="{(t+b)/2}" transform="rotate(-90 30 {(t+b)/2})" text-anchor="middle" font-size="13">{escape(ylabel)}</text>')
        a.append(f'<text x="{(l+r)/2}" y="{b+40}" text-anchor="middle" font-size="13">Depth from Pb entrance (cm)</text>')
        if indexes == [0]:
            xx=xp(tmax)
            a.append(f'<path d="M {xx} {t} V {b}" stroke="#b97723" stroke-width="1.5" stroke-dasharray="5 4"/>')
            a.append(f'<text x="{min(xx+8,r-150)}" y="{t+15}" font-size="12" fill="#985a12">Maximum: {tmax:.2f} cm</text>')
        for i in indexes:
            col=COLORS[i]
            points=' '.join(f'{xp(row[0]):.2f},{yp(row[1+2*i]):.2f}' for row in rows)
            a.append(f'<polyline points="{points}" fill="none" stroke="{col}" stroke-width="2.3"/>')
            for row in rows:
                x=xp(row[0]); v,e=row[1+2*i:3+2*i]; yy=yp(v)
                lo,hi=yp(max(0,v-e)),yp(v+e)
                a.append(f'<path d="M {x:.2f} {lo:.2f} V {hi:.2f}" stroke="{col}" opacity=".65"/><circle cx="{x:.2f}" cy="{yy:.2f}" r="2.0" fill="{col}"/>')
        if len(indexes)>1:
            for j,i in enumerate(indexes):
                xx=l+20+j*160
                a.append(f'<path d="M {xx} {y+36} h 22" stroke="{COLORS[i]}" stroke-width="3"/><text x="{xx+29}" y="{y+40}" font-size="12">{LABELS[i]}</text>')
    panel(89,[0],'MeV / primary / 5 mm','A. Longitudinal energy deposition')
    panel(385,[1,2,3],'Births / primary / 5 mm','B. Secondary production versus depth')
    a.append('<text x="60" y="705" font-size="12" fill="#526274">Secondary births are counted above Geant4 production cuts, not unique particles crossing each plane.</text></g></svg>')
    path.write_text('\n'.join(a),encoding='utf-8')

def main():
    p=argparse.ArgumentParser(); p.add_argument('directory',type=Path,nargs='?',default=Path('.')); p.add_argument('--expected',type=int); p.add_argument('--run',type=int,default=0)
    args=p.parse_args(); d=args.directory; rid=args.run
    events=load(d/f'events_run{rid}.csv'); layers=load(d/f'layers_run{rid}.csv')
    n=len(events)
    if not n or (args.expected is not None and n!=args.expected):
        raise ValueError(f'Expected {args.expected} events, found {n}')
    byevent={int(r['event']):values(r) for r in events}
    if len(byevent)!=n or set(byevent)!=set(range(n)):
        raise ValueError('Event IDs are missing or duplicated')
    grid={}
    for row in layers:
        e,i=int(row['event']),int(row['layer'])
        if e not in byevent or not 1<=i<=N or (e,i) in grid:
            raise ValueError('Unexpected or duplicate event/layer ID')
        if not math.isclose(float(row['depth_center_cm']),(i-.5)*DZ,abs_tol=1e-8):
            raise ValueError('Unexpected layer depth')
        grid[e,i]=values(row)
    if len(grid)!=n*N: raise ValueError('Missing layer rows')
    for e,v in byevent.items():
        summed=[sum(grid[e,i][k] for i in range(1,N+1)) for k in range(4)]
        if not math.isclose(summed[0],v[0],abs_tol=1e-7,rel_tol=1e-9) or tuple(summed[1:])!=v[1:]:
            raise ValueError(f'Event {e}: layer totals do not match event totals')
    rows=[]
    for i in range(1,N+1):
        row=[(i-.5)*DZ]
        for k in range(4): row.extend(stats([grid[e,i][k] for e in byevent]))
        rows.append(row)
    header=['depth_center_cm']+[f'{key}_{suffix}' for key in FIELDS for suffix in ('mean','SEM')]
    with (d/'depth_profile.csv').open('w',newline='') as f:
        w=csv.writer(f); w.writerow(header); w.writerows([[num(x) for x in row] for row in rows])
    peak=max(rows,key=lambda row:row[1]); peak_depth=peak[0]
    theory=X0*(math.log(ENERGY/EC)-.5)
    means=[stats([v[k] for v in byevent.values()]) for k in range(4)]
    if means[0][0] <= 0: raise ValueError('No energy deposited; check beam and geometry')
    lines=[f'Completed events: {n}', 'Primary: electron, nominal kinetic energy 1000 MeV', 'Pb geometry: 20 x 20 x 20 cm, 40 layers of 5 mm', 'Physics: FTFP_BERT + EM option4; range cut 0.1 mm', '',
           f'Shower maximum (mean energy deposition, bin center): {peak_depth:.2f} cm = {peak_depth/X0:.3f} X0',
           f'Peak layer mean: {peak[1]:.4f} +/- {peak[2]:.4f} MeV/primary',
           f'Depth discretization: +/- {DZ/2:.2f} cm (half-bin width, not statistical uncertainty)',
           f'Theoretical approximate electron shower maximum: {theory:.3f} cm', '',
           f'Mean total Pb deposition: {means[0][0]:.4f} +/- {means[0][1]:.4f} MeV/primary',
           f'Ratio to nominal incident kinetic energy: {100*means[0][0]/ENERGY:.3f} % (not a full energy-balance audit)', '']
    for k in range(1,4): lines.append(f'{LABELS[k]}: total {sum(v[k] for v in byevent.values())}; mean {means[k][0]:.4f} +/- {means[k][1]:.4f} births/primary')
    lines.extend(['', 'SEM = sample standard deviation / sqrt(N).', 'Secondary count: new e-, e+ and gamma generated during steps in Pb, excluding primary; dependent on production cuts.', 'The theoretical maximum is a reference, not a simulated value.', 'Validation: all event/layer IDs unique, all 40 layers present per event, nonnegative finite scores, totals consistent.', 'Reference: https://pdg.lbl.gov/2025/AtomicNuclearProperties/HTML/lead_Pb.html'])
    if peak_depth in (DZ/2,N*DZ-DZ/2): lines.append('WARNING: maximum lies in an edge layer; inspect the profile.')
    (d/'summary.txt').write_text('\n'.join(lines)+'\n',encoding='utf-8')
    plot_svg(d/'shower_profile.svg', rows, peak_depth, n)
    print('\n'.join(lines))

if __name__=='__main__': main()
