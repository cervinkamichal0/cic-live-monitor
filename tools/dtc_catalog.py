from pathlib import Path
def tables(prg):
    import struct
    raw = Path(prg).read_bytes(); data = bytes(b ^ 0xf7 for b in raw)
    off = struct.unpack_from('<I', raw, 0x84)[0]
    count = struct.unpack_from('<I', data, off)[0]
    for i in range(count):
        row = off + 4 + i * 80
        name=data[row:row+64].split(b"\0")[0].decode()
        if name not in ("FORTTEXTE","FARTMATRIX","FUMWELTTEXTE","FARTTEXTEINDIVIDUELL"): continue
        pos, _, cols, rows = struct.unpack_from('<4I', data, row + 64)
        cells = []
        for _ in range((rows + 1) * cols):
            end = data.index(0, pos); cells.append(data[pos:end].decode('cp1252')); pos = end + 1
        head = cells[:cols]
        yield name,[dict(zip(head,cells[k:k+cols])) for k in range(cols,len(cells),cols)]

import json
import unicodedata
import hashlib
import sys

def quote(text):
    return json.dumps(unicodedata.normalize('NFKD', text.replace('ß','ss')).encode('ascii','ignore').decode())

def generate(prg, dest):
    if hashlib.sha256(Path(prg).read_bytes()).hexdigest() != 'b9772cfebd0a5919f6a8017e827bbee6f40980ba049d59049ee27b72661a506f':
        raise ValueError('Expected validated D73N57B0')
    t=dict(tables(prg))
    symptoms={int(x['ARTNR'],0):x['ARTTEXT'] for x in t['FARTTEXTEINDIVIDUELL'] if x['ARTNR']!='0xXYXY'}
    symptoms.update({4098:'Circuito abierto',4335:'Valvula demasiado abierta',4462:'Etapa de salida del cilindro 2 defectuosa'})
    names={0x4a5e:'Calentador cilindro 2',0x4a5f:'Centralita de precalentamiento',0x40e9:'EGR - control de posicion'}
    labels={0x1881:'Motor',5:'Refrigerante',0x676:'Rail max. 10 ms',0x503:'Inyeccion solicitada',0x70e:'Masa aire por cilindro',0x773:'Presion antes de admision',0x12e:'Bateria',0xc1e:'Presion ambiente',0x518:'Estado motor',13:'Velocidad',0x161:'Pedal',0x77c:'Temperatura aire tras intercooler',0x5aa:'Estado regeneracion',0xbb3:'EGR posicion real',0xbc1:'EGR mando solicitado',0xbba:'EGR mando de salida',0xbed:'Mando turbo',0x809:'Posicion palomillas',0xb1e:'Mariposa',0x422:'Temperatura antes del catalizador',0xfd3:'Temperatura ambiente'}
    matrix={x['ORT']:x for x in t['FARTMATRIX']}
    idx={'-1':0,'0x0000':0,'0xFFFF':0}
    with Path(dest).open('w',encoding='ascii') as f:
        print('static const Condition conditions[]={{0,0,0,0,0},',file=f)
        i=0
        for x in t['FUMWELTTEXTE']:
            if x['UWNR'] in idx or 'X' in x['UWNR']: continue
            i+=1
            idx[x['UWNR']]=i
            num=int(x['UWNR'],0)
            width={'unsigned char':1,'unsigned int':2,'unsigned long':4}[x['UWTYP']]
            print('{%d,%s,%s,%s,%s},'%(width,float(x['MUL'])/float(x['DIV']),float(x['ADD']),quote(labels.get(num,x['UWTEXT'])),quote(x['UW_EINH'])),file=f)
        print('};\nstatic const Fault faults[]={',file=f)
        for x in t['FORTTEXTE']:
            if 'X' in x['ORT']: continue
            code=int(x['ORT'],0)
            a=matrix[x['ORT']]
            sy=[quote(symptoms.get(int(a[f'A{k}_{v}'],0),'')) for k in range(1,5) for v in range(2)]
            fields=[str(idx[x[f'UW_{k}']]) for k in range(1,25)]
            print('{%d,%s,{%s},{%s}},'%(code,quote(names.get(code,x['ORTTEXT'][5:])),','.join(sy),','.join(fields)),file=f)
        print('};',file=f)

if __name__=='__main__':
    generate(*sys.argv[1:])
