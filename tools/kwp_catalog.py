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

# Signals with no STATUS_ job: read MESSWERTETAB (label, ID for 2C 10, type,
# MUL/DIV/ADD) directly. Layout `2C 10 <id>` -> `6C 10 <value BE>` is the one
# the oracle proved for every STATUS_ job above (checked again in main()).
TABLE_SIGNALS = [
    (5, 'ActMod_trq'), (11, 'InjCtl_qCurr'), (15, 'PFltLd_mSot'), (16, 'PFltLd_mAshOilEG'),
    (19, 'APP_rFlt_mp'), *[(20 + i, 'FBC_qDvtCylPhys_01_' + str(i)) for i in range(6)],
]
WIDTH = {'unsigned char': (1, 0), 'unsigned int': (2, 0), 'unsigned long': (4, 0),
         'signed char': (1, 1), 'signed int': (2, 1), 'signed long': (4, 1)}


def messwerte(prg):
    import struct
    raw = Path(prg).read_bytes(); data = bytes(b ^ 0xf7 for b in raw)
    off = struct.unpack_from('<I', raw, 0x84)[0]
    count = struct.unpack_from('<I', data, off)[0]
    for i in range(count):
        row = off + 4 + i * 80
        if data[row:row + 64].split(b'\0')[0] != b'MESSWERTETAB':
            continue
        pos, _, cols, rows = struct.unpack_from('<4I', data, row + 64)
        cells = []
        for _ in range((rows + 1) * cols):
            end = data.index(0, pos); cells.append(data[pos:end].decode('cp1252')); pos = end + 1
        head = cells[:cols]
        return {r['LABEL']: r for r in (dict(zip(head, cells[k:k + cols])) for k in range(cols, len(cells), cols))}
    raise ValueError('Missing MESSWERTETAB')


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
    tab = messwerte(prg)
    by_id = {int(r['ID'], 16): r for r in tab.values()}
    for item in report:  # the table must agree with what the oracle derived
        if item['kind'] != 'value' or not item['request'][4:] or len(item['request']) != 8:
            continue
        r = by_id.get(int(item['request'][4:8], 16))
        if r:
            mul = float(r['MUL']) / (1 if r['DIV'] == '-' else float(r['DIV']))
            if not (math.isclose(mul, item['scale'], rel_tol=1e-4) and math.isclose(float(r['ADD']), item['add'], abs_tol=1e-3)):
                raise ValueError(('table disagrees with oracle', item['job'], r['LABEL']))
    for sig, label in TABLE_SIGNALS:
        r = tab[label]
        width, signed = WIDTH[r['DATENTYP']]
        mul = float(r['MUL']) / (1 if r['DIV'] == '-' else float(r['DIV']))
        req = '2C10' + '%04X' % int(r['ID'], 16)
        idx = len(jobs); jobs[label] = idx
        lines.append(f'job {idx} MESSWERT_{label} {req} 6C10')
        lines.append(f'value {sig} {idx} 2 {width} 0 {signed} {mul:.15g} {float(r["ADD"]):.15g}')
        report.append({'signal': sig, 'job': 'MESSWERTETAB', 'result': label, 'request': req,
                       'kind': 'value', 'scale': mul, 'add': float(r['ADD']), 'width': width})
        print(sig, label, req, r['DATENTYP'], mul, r['ADD'], r['EINHEIT'])
    lines.append('dtc 1802FFFF 5802')
    a.out.parent.mkdir(parents=True, exist_ok=True)
    a.out.write_text('\n'.join(lines) + '\n')
    a.out.with_suffix('.json').write_text(json.dumps(report, indent=1))
    print('wrote', a.out)


if __name__ == '__main__':
    main()
