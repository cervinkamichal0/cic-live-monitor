"""Independent build: public CFW headers only; no deploy and no BMW libraries."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import struct
import subprocess
import sys
import tarfile
import time
import urllib.request
import zipfile
import zlib

ROOT=Path(__file__).resolve().parents[1]
LOCK=json.loads((ROOT/'dependencies.lock.json').read_text())

def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def prepare_lvgl(archive=None):
    dep=ROOT/'out/deps/lvgl'
    archive=Path(archive) if archive else ROOT/'out/deps/lvgl.tar.gz'
    if not archive.exists():
        archive.parent.mkdir(parents=True,exist_ok=True)
        urllib.request.urlretrieve(LOCK['lvgl']['url'],archive)
    if sha(archive)!=LOCK['lvgl']['sha256']:raise ValueError('LVGL SHA256 mismatch')
    marker=dep/'.verified'
    if marker.exists() and marker.read_text()==LOCK['lvgl']['sha256']:
        return dep,sorted((dep/'src').rglob('*.c'))
    prefix='lvgl-'+LOCK['lvgl']['commit']
    with tarfile.open(archive,'r:gz') as tar:
        for item in tar:
            path=PurePosixPath(item.name)
            if path.is_absolute() or '..' in path.parts or path.parts[0]!=prefix:
                raise ValueError('Unsafe LVGL archive path')
            if item.issym() or item.islnk():raise ValueError('LVGL archive link')
            relative=path.relative_to(prefix)
            if not item.isfile() or not relative.parts:continue
            if relative.parts[0]!='src' and str(relative) not in ('lvgl.h','LICENCE.txt'):continue
            dest=dep.joinpath(*relative.parts);dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_bytes(tar.extractfile(item).read())
    marker.write_text(LOCK['lvgl']['sha256'])
    return dep,sorted((dep/'src').rglob('*.c'))

def sdk_check(sdk,dev=False):
    sdk=Path(sdk).resolve()
    for file in ('include/cicfw/module.h','include/cicfw/gfx.h'):
        if not (sdk/file).is_file():raise ValueError('CFW SDK missing: '+file)
    rev=subprocess.check_output(['git','-C',str(sdk),'rev-parse','HEAD'],text=True).strip()
    dirty=subprocess.check_output(['git','-C',str(sdk),'status','--porcelain','--',
                                   'include/cicfw/module.h','include/cicfw/gfx.h'],text=True).strip()
    if not dev and (rev!=LOCK['cfw']['revision'] or dirty):
        raise ValueError('CFW SDK revision/headers differ from lock; --dev for development only')
    return sdk,{'revision':rev,'dirty_headers':bool(dirty),
                'headers':{p:sha(sdk/p) for p in ('include/cicfw/module.h','include/cicfw/gfx.h')}}

class Compiler:
    def __init__(self,sh4=False):
        self.sh4=sh4;self.env=os.environ.copy()
        if sh4:
            host=Path(self.env.get('QNX_HOST','C:/QNX630/host/win32/x86'))
            target=Path(self.env.get('QNX_TARGET','C:/QNX630/target/qnx6'))
            self.env.update(QNX_HOST=str(host),QNX_TARGET=str(target))
            self.env['PATH']=str(host/'usr/bin')+os.pathsep+self.env.get('PATH','')
            self.bin=host/'usr/bin';self.cc=str(self.bin/('ntosh-gcc-3.3.5.exe' if os.name=='nt' else 'ntosh-gcc-3.3.5'))
        else:self.cc='gcc'
        self.out=ROOT/'out'/('sh4' if sh4 else 'host');self.out.mkdir(parents=True,exist_ok=True)
        self.logs=[]
        self.headers=hashlib.sha256(b''.join(p.read_bytes() for p in sorted((ROOT/'include').rglob('*.h')))).digest()
    def run(self,args):
        for attempt in range(10):
            try:
                result=subprocess.run([str(x) for x in args],cwd=ROOT,env=self.env,capture_output=True,text=True,timeout=45)
            except subprocess.TimeoutExpired as error:
                self.logs.append('Toolchain process timed out after 45 seconds: '+str(args[0])+'\n')
                if self.sh4 and attempt<2:continue
                (self.out/'compile.log').write_text(''.join(self.logs),encoding='utf-8')
                raise RuntimeError('Toolchain process timed out: '+str(args[0])) from error
            except OSError as error:
                if self.sh4 and getattr(error,'winerror',None)==623 and attempt<9:
                    time.sleep(.3);continue
                raise
            self.logs.append(result.stdout+result.stderr)
            if not result.returncode:return result.stdout
            if not self.sh4 or not any(s in result.stderr for s in ('fork','heap allocated','died')):break
            time.sleep(.3)
        (self.out/'compile.log').write_text(''.join(self.logs),encoding='utf-8')
        raise RuntimeError(' '.join(str(x) for x in args)+'\n'+result.stdout+result.stderr)
    def compile(self,source,flags):
        source=Path(source).resolve()
        if self.sh4:flags=['-m4','-ml','-D_QNX_SOURCE',*['-W' if f=='-Wextra' else f for f in flags]]
        headers=b'' if source.is_relative_to(ROOT/'out/deps') else self.headers
        key=hashlib.sha256((str(source)+'\0'+' '.join(flags)).encode()+source.read_bytes()+headers).hexdigest()[:20]
        obj=self.out/(source.stem+'-'+key+'.o')
        if not obj.exists():self.run([self.cc,*flags,'-c',source,'-o',obj])
        return obj
    def link(self,name,objs,flags=()):
        binary=self.out/name
        self.run([self.cc,*(['-m4','-ml'] if self.sh4 else []),
                  *[p.relative_to(ROOT).as_posix() for p in objs],*flags,'-o',binary])
        if self.sh4:
            tool=self.bin/('ntosh-strip.exe' if os.name=='nt' else 'ntosh-strip')
            self.run([tool,binary])
        (self.out/'compile.log').write_text(''.join(self.logs),encoding='utf-8')
        return binary

def png_from_ppm(path):
    data=path.read_bytes();magic,dim,maxv,rgb=data.split(b'\n',3);w,h=map(int,dim.split())
    assert magic==b'P6' and maxv==b'255' and len(rgb)==w*h*3
    def chunk(tag,body):return struct.pack('>I',len(body))+tag+body+struct.pack('>I',zlib.crc32(tag+body)&0xffffffff)
    raw=b''.join(b'\0'+rgb[y*w*3:(y+1)*w*3] for y in range(h))
    path.with_suffix('.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+
                                        chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))

def build_ui(c,dep,sources):
    flags=['-std=gnu99','-Os','-Wall','-Wextra','-DLV_CONF_INCLUDE_SIMPLE','-Isrc','-Iinclude','-I'+str(dep)]
    # Configuration hash is in object flags so config changes invalidate the cache.
    flags+=['-DN57_LV_CONFIG=0x'+sha(ROOT/'src/lv_conf.h')[:8]]
    objects=[]
    for i,source in enumerate([ROOT/'src/ui.c',*sources]):
        objects.append(c.compile(source,flags))
        if i%50==0:print(f'LVGL {i+1}/{len(sources)+1}',flush=True)
    return objects,flags

def check_elf(path,shared=False):
    data=path.read_bytes()
    if data[:6]!=b'\x7fELF\x01\x01' or struct.unpack_from('<H',data,18)[0]!=42:
        raise ValueError('Expected SH4 ELF32 little-endian: '+str(path))
    if struct.unpack_from('<H',data,16)[0]!=(3 if shared else 2):raise ValueError('Wrong ELF type')

def package(binaries,dep,sdk_info):
    target=ROOT/'out/pkg/plugins/n57-monitor';target.mkdir(parents=True,exist_ok=True)
    expected=set(binaries)|{'plugin.ini','LVGL-LICENCE.txt','dependencies.lock.json','README.md','n57-d73-ident.profile'}
    if {p.name for p in target.iterdir()}-expected:raise ValueError('Unexpected stale package files')
    for name,path in binaries.items():check_elf(path,name.endswith('.so'));shutil.copyfile(path,target/name)
    for source,name in [(ROOT/'packaging/plugin.ini','plugin.ini'),(dep/'LICENCE.txt','LVGL-LICENCE.txt'),
                        (ROOT/'dependencies.lock.json','dependencies.lock.json'),(ROOT/'README.md','README.md'),
                        (ROOT/'profiles/n57-d73-ident.profile','n57-d73-ident.profile')]:
        shutil.copyfile(source,target/name)
    receipt={'app':'N57 Monitor','version':'0.1.0','state':'BUILD_ONLY_NOT_VEHICLE_VALIDATED',
             'cfw':sdk_info,'dependencies':LOCK,'files':{p.name:{'bytes':p.stat().st_size,'sha256':sha(p)} for p in sorted(target.iterdir())}}
    (ROOT/'out/receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
    with zipfile.ZipFile(ROOT/'out/n57-monitor-0.1.0-cfw.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in sorted(target.iterdir()):
            info=zipfile.ZipInfo('plugins/n57-monitor/'+p.name,(1980,1,1,0,0,0));info.create_system=3
            info.external_attr=(0o100755 if p.name in binaries else 0o100644)<<16
            z.writestr(info,p.read_bytes(),compress_type=zipfile.ZIP_DEFLATED)
        z.write(ROOT/'out/receipt.json','receipt.json')
    print('Package:',ROOT/'out/n57-monitor-0.1.0-cfw.zip')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--host-test',action='store_true')
    p.add_argument('--sh4',action='store_true');p.add_argument('--dev',action='store_true')
    p.add_argument('--sdk',default=os.environ.get('CFW_SDK_DIR'));p.add_argument('--lvgl-archive',default=os.environ.get('LVGL_ARCHIVE'))
    args=p.parse_args()
    if not args.sdk:p.error('Set CFW_SDK_DIR or --sdk')
    sdk,sdk_info=sdk_check(args.sdk,args.dev);dep,sources=prepare_lvgl(args.lvgl_archive)
    c=Compiler(args.sh4);objs,flags=build_ui(c,dep,sources)
    common=['-std=gnu99','-Os','-Wall','-Wextra','-fPIC','-Iinclude','-I'+str(sdk/'include'),
            '-DN57_CFW_HEADERS=0x'+hashlib.sha256(json.dumps(sdk_info['headers'],sort_keys=True).encode()).hexdigest()[:8]]
    core=c.compile(ROOT/'src/core.c',common)
    if args.host_test and not args.sh4:
        test=c.compile(ROOT/'tests/test_ui.c',flags)
        binary=c.link('test_ui.exe' if os.name=='nt' else 'test_ui',[*objs,core,test],['-lm'])
        (ROOT/'out/preview').mkdir(parents=True,exist_ok=True)
        for w in ('1280','800'):subprocess.run([str(binary),w],cwd=ROOT,check=True)
        for ppm in (ROOT/'out/preview').glob('*.ppm'):png_from_ppm(ppm)
    elif args.sh4:
        ipc=c.compile(ROOT/'src/ipc.c',common)
        profile=c.compile(ROOT/'src/profile.c',common);transport=c.compile(ROOT/'src/transport.c',common)
        storage=c.compile(ROOT/'src/storage.c',common)
        control=c.compile(ROOT/'src/control.c',common)
        runtime=c.compile(ROOT/'src/renderer.c',[*flags,*common])
        binaries={'n57-render':c.link('n57-render',[*objs,core,control,ipc,storage,runtime],['-lm','-lsocket']),
                  'n57-collect':c.link('n57-collect',[core,control,ipc,storage,profile,transport,c.compile(ROOT/'src/collector.c',common)],['-lm','-lsocket']),
                  'n57-probe':c.link('n57-probe',[core,profile,transport,c.compile(ROOT/'tools/probe.c',common)],['-lm','-lsocket'])}
        module=c.compile(ROOT/'src/module.c',[*common,'-fPIC'])
        binaries['n57_monitor.so']=c.link('n57_monitor.so',[module,ipc,core],['-shared','-Wl,-z,defs','-lsocket','-lm'])
        if not args.dev:package(binaries,dep,sdk_info)
        else:print('Development SH4 build only; no release package with unlocked SDK')
    else:p.error('Choose --host-test or --sh4')

if __name__=='__main__':main()
