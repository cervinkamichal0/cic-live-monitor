"""Package only offline-checked, unverified profiles and their coverage index."""
from pathlib import Path
import csv
import json
import subprocess
import zipfile
from series_ef import BASE, ROOT, catalog

LABELS='RPM Refrigerante Aceite MAP Atmosferica Par ObjetivoTurbo Rail ObjetivoRail Admision Caudal Inyeccion Escape EntradaDPF DiferencialDPF Hollin Ceniza Regeneracion DesdeRegeneracion Acelerador Cil1 Cil2 Cil3 Cil4 Cil5 Cil6 Encendido Lambda1 Lambda2 Mariposa Wastegate BajaPresion'.split()
exe=ROOT/'out/ef-decode.exe'
subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-Iinclude','src/core.c','src/profile.c',
                'tests/ef_decode.c','-lm','-o',str(exe)],cwd=ROOT,check=True)
items=json.loads((BASE/'coverage.json').read_text(encoding='utf8'))
assert {i['ecu']:i['identifiers'] for i in items}==catalog()
files=[]
total=passed=count=0
missing=[]
with (BASE/'inventario.csv').open('w',encoding='utf-8-sig',newline='') as stream:
    writer=csv.writer(stream,delimiter=';')
    writer.writerow(['Serie','Centralita','Descripcion BMW','Protocolo','Direccion hex','Variante hex','Diagnosis hex','Estado','Indicadores','Datos'])
    for item in items:
        ecu=item['ecu']
        signals=item.get('signals',{})
        state='Sin PRG' if item['state']=='missing PRG' else 'Sin lecturas'
        if signals:
            file=BASE/'profiles'/(ecu+'.profile')
            text=file.read_text(encoding='ascii').splitlines()
            assert 'verified 0' in text and 'name '+ecu in text
            data=[]
            for key,signal in signals.items():
                assert signal['line'] in text
                if signal['line'].startswith('bit '):
                    mask=int(signal['line'].split()[-1],16)
                    pairs=[(0,0),(mask,1),(255-mask,0),(255,1)]
                else:pairs=[(raw,value*signal['factor']) for raw,value in signal['samples']]
                data.extend(f'{key} {raw} {value:.17g}\n' for raw,value in pairs)
            result=subprocess.run([str(exe),str(file)],input=''.join(data),text=True,capture_output=True,check=True)
            cases,accepted,seen=map(int,result.stdout.split())
            assert cases==len(data)
            for key in signals:
                if not seen>>int(key)&1:missing.append((ecu,key))
            total+=cases
            passed+=accepted
            count+=len(signals)
            files.append(file)
            state='Candidato de banco'
        for r in item['identifiers']:
            writer.writerow([r['series'],ecu,r['name'],r['protocol'],r['address'],r['variant'],r['diag'],state,
                             len(signals),', '.join(LABELS[s] for s in sorted(map(int,signals)))])
print('Profiles, signals, samples, accepted, no in-range sample',len(files),count,total,passed,len(missing),missing[:8])
if missing:raise ValueError('No valid sample: '+str(missing))
out=ROOT/'out/N57-perfiles-E-F-banco.zip'
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
    for file in files+[BASE/'inventario.csv',BASE/'coverage.json']:
        z.write(file,file.relative_to(BASE))
    z.writestr('LEEME.txt','Perfiles privados de banco. No instalar directamente. Todos llevan verified 0.\n'
               'El inventario incluye las variantes sin PRG. Una centralita puede corresponder a varios motores.\n'
               'Validar identidad completa, equipamiento, unidades y valores en el vehiculo antes de activar cada perfil.\n'
               'Las centralitas secundarias requieren soporte de conexion independiente.\n')
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None and len(z.namelist())==len(files)+3
print(out)
