from pathlib import Path
import json
import os
import subprocess
import sys
import re

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from kwp_catalog import EXE

def check(prg,binary,code,status,size,symptom):
    raw=bytes.fromhex('5701'+code+status)+bytes(range(1,size+8))
    data=json.loads(subprocess.check_output(['dotnet',str(EXE),prg,'FS_LESEN_DETAIL','0x'+code],
                    env=dict(os.environ,BENCH_RAW=raw.hex())))
    ref=data['results'][1]
    assert data['results'][-1]['JOB_STATUS']=='OKAY' and ref['F_SYMPTOM_NR']==symptom
    lines=subprocess.check_output([binary,raw.hex()],text=True).splitlines()
    assert lines[0].startswith(code) and ('Presente' in lines[0])==(status=='61')
    assert str(ref['F_HFK'])+' veces' in lines[2] and str(ref['F_UW_KM'])+' km' in lines[2]
    assert ref['F_PCODE_STRING'] in lines[3]
    assert len(lines)==4+ref['F_UW_ANZ']
    for i,line in enumerate(lines[4:],1):
        key='F_UW'+str(i)
        value=ref[key+'_WERT']
        if isinstance(value,str):
            assert line.endswith('0x'+value)
        else:
            result=re.search(r'  (-?[0-9.]+) (.*)$',line)
            assert result and abs(float(result[1])-value)<.00501,(line,value)
            assert result[2]==ref[key+'_EINH'],(line,ref[key+'_EINH'])
    print(code,ref['F_UW_ANZ'],'OK')

if __name__=='__main__':
    for args in [('4A5E','21',30,4098),('4A5F','61',30,4462),('40E9','21',25,4335)]:
        check(sys.argv[1],sys.argv[2],*args)
