"""Generate a PRIVATE KWP2000 profile (DDE7.3 N57, D73N57B0) with EdiabasLib.

KWP DDE jobs read live values with `2C 10 <id>[<id>...]` -> `6C 10 <data>` (no id echo).
For each signal the job runs on the host oracle with a generic bench (no
adapter); the response layout (offset, width, byte order, sign, scale, add or
bit) is derived by perturbing payload bytes and then cross-checked.
Output stays verified 0 until the car confirms identity and values.
"""
import argparse, hashlib, json, math, os, subprocess
from pathlib import Path
from prepare_reference import ROOT, REVISION

EXE = ROOT / 'out/reference/bin/net8.0-windows10.0.26100.0/Reference.dll'

# signal index (src/core.c) -> (job, result name, unit factor)
SIGNALS = [
    (0, 'STATUS_MOTORDREHZAHL', 'STAT_MOTORDREHZAHL_WERT', 1),
    (1, 'STATUS_KUEHLMITTELTEMPERATUR', 'STAT_KUEHLMITTELTEMPERATUR_WERT', 1),
    (2, 'STATUS_OELNIVEAU', 'STATUS_OELTEMPERATUR_WERT', 1),
    (3, 'STATUS_LADEDRUCK_IST', 'STAT_LADEDRUCK_IST_WERT', 1),
    (4, 'STATUS_ATMOSPHAERENDRUCK', 'STAT_ATMOSPHAERENDRUCK_WERT', 1),
    (6, 'STATUS_LADEDRUCK_SOLL', 'STAT_LADEDRUCK_SOLL_WERT', 1),
    (7, 'STATUS_RAILDRUCK_IST', 'STAT_RAILDRUCK_IST_WERT', 1),
    (8, 'STATUS_RAILDRUCK_SOLL', 'STAT_RAILDRUCK_SOLL_WERT', 1),
    (9, 'STATUS_ANSAUGLUFTTEMPERATUR', 'STAT_ANSAUGLUFTTEMPERATUR_WERT', 1),
    (10, 'STATUS_LMM_MASSE', 'STAT_LMM_MASSE_WERT', 1),
    (12, 'STATUS_ABGASTEMPERATUR_KAT', 'STAT_ABGASTEMPERATUR_KAT_WERT', 1),
    (13, 'STATUS_ABGASTEMPERATUR_CSF', 'STAT_ABGASTEMPERATUR_CSF_WERT', 1),
    (14, 'STATUS_DIFFERENZDRUCK_CSF', 'STAT_DIFFERENZDRUCK_CSF_WERT', 1),
    (17, 'STATUS_REGENERATION_CSF', 'STAT_REGENERATION_LAEUFT_WERT', 1),
    (18, 'STATUS_REGENERATION_CSF', 'STAT_REGENERATION_FAHRSTRECKE_WERT', 1),
]
N = 16  # payload bytes offered by the bench


def run(prg, job, payload):
    env = dict(os.environ, BENCH_GENERIC='1')
    p = subprocess.run(['dotnet', str(EXE), str(prg), job, '', payload.hex()],
                       capture_output=True, text=True, env=env, check=True)
    d = json.loads(p.stdout)
    if d.get('error'):
        raise ValueError((job, d['error']))
    return d


def value(d, name):
    for r in d['results']:
        for k, v in r.items():
            if k.upper() == name.upper():
                return v
    raise KeyError(name)


def derive(prg, job, name):
    zero = bytes(N)
    d0 = run(prg, job, zero)
    req = d0['exchanges'][-1]['request']
    v0 = value(d0, name)
    deltas = []
    for i in range(N):
        p = bytearray(N); p[i] = 0x10   # 0x10, not 1: some results are rounded
        deltas.append((value(run(prg, job, bytes(p)), name) - v0) / 16.0)
    used = [i for i, x in enumerate(deltas) if abs(x) > 1e-12]
    if not used:  # boolean flag: search a single bit
        for i in range(N):
            for bit in range(8):
                p = bytearray(N); p[i] = 1 << bit
                if value(run(prg, job, bytes(p)), name) != v0:
                    return req, {'kind': 'bit', 'offset': i, 'width': 1, 'mask': 1 << bit}
        raise ValueError(('no bytes affect', job, name))
    lo, hi = min(used), max(used)
    width = hi - lo + 1
    if width not in (1, 2, 4) or len(used) != 1:
        # multi-byte: lowest weight byte is the LSB
        pass
    # Byte order from the single-byte deltas, then fit on large raw values:
    # some jobs special-case tiny raws (DIFFERENZDRUCK_CSF), so 0/1 are not
    # trusted for scale/add.
    w_first, w_last = deltas[lo], deltas[hi]
    little = int(width > 1 and abs(w_first) < abs(w_last))
    order = 'little' if little else 'big'
    bits = 8 * width

    def at(raw):
        q = bytearray(N); q[lo:lo + width] = raw.to_bytes(width, order)
        return value(run(prg, job, bytes(q)), name)
    top = 1 << (bits - 1)
    signed = int(at(top) < at(top - 1))
    ra, rb = (1 << (bits - 3), 3 << (bits - 3)) if signed else (1 << (bits - 2), 3 << (bits - 2))
    va, vb = at(ra), at(rb)
    scale = (vb - va) / (rb - ra)
    add = va - ra * scale
    for raw in ([0x12, 0x1234, 0x123456, 0x12345678][width - 1], (5 << (bits - 3)) - 7):
        r = raw - (1 << bits) if signed and raw & top else raw
        got, want = at(raw), r * scale + add
        rounded = float(got).is_integer() and float(va).is_integer() and float(vb).is_integer()
        if not math.isclose(got, want, rel_tol=1e-6, abs_tol=1.0 if rounded else 1e-6):
            raise ValueError(('nonlinear', job, name, hex(raw), got, want))
    return req, {'kind': 'value', 'offset': lo, 'width': width, 'little': little,
                 'signed': signed, 'scale': scale, 'add': add}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--prg', required=True, type=Path)
    cli.add_argument('--out', type=Path, default=ROOT / 'private/diagnosis/dde-kwp.profile')
    cli.add_argument('--tester', default='f7')
    cli.add_argument('--identity', default='', help='observed 1A80 response from the car (5A80...)')
    a = cli.parse_args()
    prg = a.prg.resolve()
    if prg.stem.lower() != 'd73n57b0':
        raise SystemExit('Only D73N57B0 mapped')
    digest = hashlib.sha256(prg.read_bytes()).hexdigest()
    ident = a.identity.lower()
    if ident and (not ident.startswith('5a80') or len(ident) > 128):
        raise SystemExit('identity must be an observed 5A80 response, max 64 bytes')
    lines = ['N57PROFILE 3', 'name D73N57B0-kwp-candidate', 'target 12', 'tester ' + a.tester,
             'verified ' + ('1' if ident else '0'),
             'evidence ' + ('car-identity-1A80-via-MOIP-F7-values-host-oracle' if ident
                            else 'host-oracle-only-not-vehicle-validated'),
             'provenance ' + digest, 'reference ' + REVISION]
    if ident:
        lines.append('identity ' + ident)
    jobs = {}
    report = []
    for sig, job, name, unit in SIGNALS:
        req, m = derive(prg, job, name)
        if not req.startswith('2C10'):
            raise ValueError((job, req))
        if job not in jobs:
            jobs[job] = len(jobs)
            lines.append(f'job {jobs[job]} {job} {req} 6C10')
        idx = jobs[job]
        off = 2 + m['offset']
        if m['kind'] == 'bit':
            lines.append(f'bit {sig} {idx} {off} 1 {m["mask"]:02x}')
        else:
            lines.append(f'value {sig} {idx} {off} {m["width"]} {m["little"]} {m["signed"]} '
                         f'{m["scale"] * unit:.15g} {round(m["add"] * unit, 9):.15g}')
        report.append({'signal': sig, 'job': job, 'result': name, 'request': req, **m})
        print(sig, job, req, m)
    lines.append('dtc 1802FFFF 5802')
    a.out.parent.mkdir(parents=True, exist_ok=True)
    a.out.write_text('\n'.join(lines) + '\n')
    a.out.with_suffix('.json').write_text(json.dumps(report, indent=1))
    print('wrote', a.out)


if __name__ == '__main__':
    main()
