"""Fetch/build the pinned host oracle. Does not read PRGs or connect to a car."""
import concurrent.futures
import hashlib
import json
from pathlib import Path
import subprocess
import urllib.request

ROOT=Path(__file__).resolve().parents[1]
REVISION='568ce0e1ef0393293ed9202db46f20e083b45b48'
UPSTREAM=ROOT/'out/deps/ediabaslib'

def prepare():
    tree=json.loads(urllib.request.urlopen('https://api.github.com/repos/uholeschak/ediabaslib/git/trees/'+REVISION+'?recursive=1',timeout=60).read())
    if tree.get('truncated') or tree['sha']!=REVISION:raise ValueError('Incomplete upstream tree')
    files=[t for t in tree['tree'] if t['type']=='blob' and
           (t['path'].startswith('EdiabasLib/EdiabasLib/') or t['path'] in ('license.md','Tools/BESTDIS/Program.cs'))]
    def fetch(t):
        dest=UPSTREAM/t['path']
        if not dest.exists():
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_bytes(urllib.request.urlopen('https://raw.githubusercontent.com/uholeschak/ediabaslib/'+REVISION+'/'+t['path'],timeout=60).read())
        data=dest.read_bytes()
        if hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()!=t['sha']:raise ValueError('Upstream hash mismatch: '+t['path'])
        return t['path'],hashlib.sha256(data).hexdigest()
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:hashes=dict(pool.map(fetch,files))
    subprocess.run(['dotnet','build',str(UPSTREAM/'EdiabasLib/EdiabasLib/EdiabasLib.csproj'),
                    '-f','net8.0-windows10.0.26100.0','-p:TargetFrameworks=net8.0-windows10.0.26100.0','-v:q'],check=True,cwd=ROOT)
    subprocess.run(['dotnet','build',str(ROOT/'tools/ediabas-reference/Reference.csproj'),'-v:q'],check=True,cwd=ROOT)
    best=ROOT/'out/reference/bestdis';best.mkdir(parents=True,exist_ok=True)
    source=(UPSTREAM/'Tools/BESTDIS/Program.cs').resolve().as_posix()
    (best/'Best.csproj').write_text('<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net8.0</TargetFramework><StartupObject>Entry</StartupObject><NuGetAudit>false</NuGetAudit></PropertyGroup><ItemGroup><Compile Include="'+source+'" /></ItemGroup></Project>')
    (best/'Entry.cs').write_text('class Entry { static int Main(string[] a) { System.Text.Encoding.RegisterProvider(System.Text.CodePagesEncodingProvider.Instance); return (int)typeof(BESTDIS.Program).GetMethod("Main",System.Reflection.BindingFlags.NonPublic|System.Reflection.BindingFlags.Static).Invoke(null,new object[]{a}); } }')
    subprocess.run(['dotnet','build',str(best/'Best.csproj'),'-v:q'],check=True,cwd=ROOT)
    artifacts=['out/deps/ediabaslib/EdiabasLib/EdiabasLib/bin/Debug/net8.0-windows10.0.26100.0/EdiabasLib.dll',
               'out/reference/bin/net8.0-windows10.0.26100.0/Reference.dll',
               'out/reference/bestdis/bin/Debug/net8.0/Best.dll']
    (ROOT/'out/reference/receipt.json').write_text(json.dumps({'revision':REVISION,'sources':hashes,
        'artifacts':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in artifacts}},indent=2)+'\n')
    print('Host oracle and BESTDIS prepared:',REVISION)

if __name__=='__main__':prepare()
