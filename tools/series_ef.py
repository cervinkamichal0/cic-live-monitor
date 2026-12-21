"""Shared catalog and isolated offline EdiabasLib process for each ECU."""
import json
import subprocess
from pathlib import Path
from prepare_reference import ROOT
BASE=ROOT/'private/series-ef'
DLL=ROOT/'out/batch/net8.0-windows10.0.26100.0/Batch.dll'
def catalog():
    result={}
    for line in (ROOT.parent/'cic-bmw-diagnostics/catalog/ecus.tsv').read_text(encoding='utf-8-sig').splitlines():
        s,proto,addr,var,diag,ecu,group,name=line.split('\t',7)
        if group in ('G_MOTOR','D_MOTOR','G_MOTOR2','D_MOTOR2') and s.startswith(('E','F')):
            result.setdefault(ecu,[]).append(dict(series=s,protocol=proto,address=addr,variant=var,diag=diag,name=name))
    return result

def prg(ecu):
    return next((p for folder in ('ECU','EnglishEcu') if (p:=Path('C:/EDIABAS')/folder/(ecu+'.prg')).exists()),None)

class Bench:
    def __init__(self,path):
        self.p=subprocess.Popen(['dotnet',str(DLL),str(path)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,encoding='utf8')
    def run(self,job,arg='',data=bytes(32)):
        self.p.stdin.write(job+'\t'+arg+'\t'+data.hex()+'\n')
        self.p.stdin.flush()
        return json.loads(self.p.stdout.readline())
    def close(self):
        self.p.stdin.close()
        self.p.wait(timeout=10)
