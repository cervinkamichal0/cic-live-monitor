"""Generate a PRIVATE candidate profile, proving each conversion with EdiabasLib.

The host oracle never opens an adapter. Generated profiles remain verified 0;
--identity supplies an observed response, never a simulated identity.
"""
import argparse
import hashlib
import json
import math
import re
from pathlib import Path
import shutil
import struct
import subprocess
from prepare_reference import ROOT,REVISION

# Select semantics by PRG label, not guessed DIDs. None means unavailable.
# Corrections use physical cylinder order, not the PRG's firing-order job.
LABELS=['Epm_nEng','OBD_PID05_CEngDsT_tSens','Oz_tempf','PCR_pBDes',
        'EnvP_p','ActMod_trq','PCR_pDesVal','RailP_pCurr','Rail_pSetPoint','OBD_PID0F_Air_tSensTAFS',
        'OBD_PID10_AFS_dmSens','InjCtl_qCurr','Exh_tOxiCatUs','Exh_tPFltUs',
        'Exh_pAdapPPFltDiff','PFltLd_mSot','PFltLd_mAshOilEG','CoEOM_stOpModeAct','PFltRgn_lSnceRgn','APP_rFlt_mp',
        *['FBC_qDvtCylPhys_'+str(i) for i in range(6)]]
WIDTH={'unsigned char':1,'unsigned int':2,'unsigned long':4,'signed char':1,'signed int':2,'signed long':4}

def table(path):
    raw=Path(path).read_bytes();data=bytes(b^0xf7 for b in raw)
    off=struct.unpack_from('<I',raw,0x84)[0]
    count=struct.unpack_from('<I',data,off)[0]
    if count>4096:raise ValueError('Table count')
    for i in range(count):
        row=off+4+i*80
        if data[row:row+64].split(b'\0')[0]!=b'SG_FUNKTIONEN':continue
        pos,_,cols,rows=struct.unpack_from('<4I',data,row+64)
        if not 1<=cols<=32 or rows>20000:raise ValueError('Table dimensions')
        all_rows=[]
        for _ in range(rows+1):
            cells=[]
            for _ in range(cols):
                end=data.index(0,pos);cells.append(data[pos:end].decode('cp1252'));pos=end+1
            all_rows.append(cells)
        return [dict(zip(all_rows[0],r)) for r in all_rows[1:]]
    raise ValueError('Missing SG_FUNKTIONEN')

def oracle(prg,job,arg,payload):
    exe=ROOT/'out/reference/bin/net8.0-windows10.0.26100.0/Reference.dll'
    p=subprocess.run(['dotnet',str(exe),str(prg),job,arg,payload],capture_output=True,text=True,check=True)
    result=json.loads(p.stdout)
    if result.get('error') or not any(r.get('JOB_STATUS')=='OKAY' for r in result['results']):raise ValueError(result)
    return result

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--prg',required=True,type=Path);cli.add_argument('--out',type=Path,default=ROOT/'private/diagnosis')
    cli.add_argument('--identity',default='');a=cli.parse_args()
    prg=a.prg.resolve();out=a.out.resolve()
    # Keep private artefacts under an explicitly ignored workspace directory.
    if not (out.is_relative_to(ROOT/'private') or out.is_relative_to(ROOT/'out')):cli.error('--out must be under private/ or out/')
    out.mkdir(parents=True,exist_ok=True)
    if prg.stem.lower()!='d73n57a0':raise ValueError('Only D73N57A0 semantics selected; other variants need separate mappings')
    receipt=json.loads((ROOT/'out/reference/receipt.json').read_text())
    if receipt['revision']!=REVISION:raise ValueError('Oracle revision mismatch')
    for path,digest in receipt['artifacts'].items():
        if hashlib.sha256((ROOT/path).read_bytes()).hexdigest()!=digest:raise ValueError('Oracle binary changed: '+path)
    rows=table(prg);by_label={r['LABEL']:r for r in rows}
    # Derive the MAP label from its explicit PRG job, avoiding naming guesses.
    map_probe=oracle(prg,'STATUS_LADEDRUCK_IST','','0000')
    definition=map_probe['exchanges'][-2]['request']
    map_id=int(definition[8:12],16)
    LABELS[3]=next(r['LABEL'] for r in rows if int(r['ID'],0)==map_id)
    digest=hashlib.sha256(prg.read_bytes()).hexdigest()
    identity=a.identity.lower()
    if identity and (not identity.startswith('62f150') or len(bytes.fromhex(identity))<4 or len(identity)>128):raise ValueError('Expected observed 62F150 response, max 64 bytes')
    lines=['N57PROFILE 2','name D73N57A0-candidate','target 12','tester f4','verified 0',
           'evidence host-oracle-only-not-vehicle-validated','provenance '+digest,'reference '+REVISION]
    if identity:lines.append('identity '+identity)
    defs=re.findall(r'\{"[^"\n]*","[^"\n]*",(-?[\d.]+),(-?[\d.]+),\d+\}',(ROOT/'src/core.c').read_text())
    if len(defs)!=28:raise ValueError('Signal bounds missing')
    jobs=[];checks=[];catalog=[]
    for signal,label in enumerate(LABELS):
        if signal==5:continue  # Torque is acquired atomically with RPM.
        index=len(jobs)
        specs=[(signal,by_label[label])]
        if signal==0:
            specs.append((5,by_label[LABELS[5]]))
            job='STATUS_BLOCK_LESEN';arg='3;JA;LABEL;'+LABELS[0]+';'+LABELS[5]
            base=bytes.fromhex('17706666')
        elif signal==17:
            job='STATUS_REGENERATION_CSF';arg='';base=bytes(14)
        else:
            job='STATUS_LESEN';arg='LABEL;'+label;base=bytes(WIDTH[specs[0][1]['DATENTYP']])
        exchanges=None
        value_lines=[];job_results=[]
        for sid,r in specs:
            width=WIDTH[r['DATENTYP']];signed=r['DATENTYP'].startswith('signed')
            offset=5 if sid==5 else (4 if sid==17 else 3)
            mask=2 if sid==17 else 0
            scale=float(r['MUL'])/(1 if r['DIV']=='-' else float(r['DIV']));add=float(r['ADD'])
            unit_factor=.001 if sid==18 else 1
            name='STAT_REGENERATION_LAEUFT_WERT' if sid==17 else r['RESULTNAME']
            lo,hi=map(float,defs[sid]);limit=(1<<(width*8))-1
            raw_values={0,1,(1<<(width*8-1))-1,1<<(width*8-1),limit}
            if mask:
                raw_values.update(1<<bit for bit in range(32))
                raw_values.update([2,3,0xfffffffd,0x80000002])
            else:
                for value in (lo,(lo+hi)/2,hi):
                    raw_values.add(max(0,min(limit,round((value/unit_factor-add)/scale))))
            samples=[]
            for raw in sorted(raw_values):
                payload=bytearray(base);payload[offset-3:offset-3+width]=raw.to_bytes(width,'big')
                res=oracle(prg,job,arg,payload.hex())
                value=next(v for result in res['results'] for k,v in result.items() if k.upper()==name.upper())
                numeric=raw-(1<<(width*8)) if signed and raw&(1<<(width*8-1)) else raw
                expected=int(bool(raw&mask)) if mask else numeric*scale+add
                if not math.isclose(value,expected,rel_tol=1e-10,abs_tol=1e-8):raise ValueError((label,raw,value,expected))
                samples.append({'response':res['exchanges'][-1]['response'],'value':value*unit_factor})
                if exchanges and [e['request'] for e in exchanges]!=[e['request'] for e in res['exchanges']]:raise ValueError('Data-dependent job sequence')
                exchanges=res['exchanges']
            if mask:value_lines.append(f'bit {sid} {index} {offset} {width} {mask:08x}')
            else:value_lines.append(f'value {sid} {index} {offset} {width} 0 {int(signed)} {scale*unit_factor:.15g} {add*unit_factor:.15g}')
            checks.append({'job':index,'signal':sid,'samples':samples})
            job_results.append({'signal':sid,'result':name,'unit':r['EINHEIT'],
                                'app_unit':'boolean' if mask else ('km' if sid==18 else r['EINHEIT']),
                                'label':r['LABEL'],'bit_mask':mask})
            catalog.append({'signal':sid,'available':True,'job':index})
        read=exchanges[-1]
        if read['target']!=0x12:raise ValueError('Unexpected ECU')
        lines.append(f'job {index} {job} {read["request"]} {read["response"][:6]}')
        for step in exchanges[:-1]:lines.append(f'step {index} {step["request"]} {step["response"]}')
        lines.extend(value_lines)
        jobs.append({'signals':[sid for sid,_ in specs],'job':job,'arguments':arg,'results':job_results,'exchanges':exchanges})
    catalog.sort(key=lambda c:c['signal'])
    dtc=oracle(prg,'FS_LESEN','','');request=dtc['exchanges'][0]['request']
    lines.append('dtc '+request+' 5902')
    profile=out/'dde.profile';profile.write_text('\n'.join(lines)+'\n')
    # Prove the native decoder, including physical bounds, against the oracle.
    driver=ROOT/'out/host/diag-driver.exe'
    for check in checks:
        lo,hi=map(float,defs[check['signal']])
        for sample in check['samples']:
            p=subprocess.run([str(driver),'decode',str(profile),str(check['job']),sample['response']],capture_output=True,text=True,check=True)
            if lo<=sample['value']<=hi:
                values={int(line.split()[1]):float(line.split()[2]) for line in p.stdout.splitlines() if line.startswith('value ')}
                actual=values[check['signal']]
                if not math.isclose(actual,sample['value'],rel_tol=1e-9,abs_tol=1e-7):raise ValueError(p.stdout)
            elif f'reject {check["signal"]}' not in p.stdout.splitlines():raise ValueError(p.stdout)
    # BESTDIS writes beside its input: work on a private copy, never C:/EDIABAS.
    copy=out/prg.name;shutil.copyfile(prg,copy)
    subprocess.run(['dotnet',str(ROOT/'out/reference/bestdis/bin/Debug/net8.0/Best.dll'),str(copy)],check=True,stdout=subprocess.DEVNULL)
    copy.unlink()
    report={'prg_sha256':digest,'ediabaslib':REVISION,'state':'HOST_CONTRASTED_NOT_VEHICLE_VALIDATED',
            'signals':catalog,'jobs':jobs,'dtc':dtc,'native_comparisons':sum(len(c['samples']) for c in checks)}
    (out/'catalog.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
    print(len(catalog),'signals contrasted in',len(jobs),'jobs;',report['native_comparisons'],'native/oracle comparisons;',profile)

if __name__=='__main__':main()
