"""Verify app-only package contents, receipt, checksums and target ELF files."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import zipfile

REQUIRED={'plugin.ini','n57_monitor.so','n57-render','n57-restore','n57-collect','n57-probe',
          'dependencies.lock.json','README.md','n57-d73-ident.profile'}
PREFIX='plugins/n57-monitor/'

def verify_renderer_link(data,soname):
    """Reject static LVGL, wrong NEEDED or reliance on a shell's library path."""
    shoff,=struct.unpack_from('<I',data,32)
    entsize,count,names=struct.unpack_from('<HHH',data,46)
    sections=[struct.unpack_from('<IIIIIIIIII',data,shoff+i*entsize) for i in range(count)]
    def string(section,offset):
        start=section[4]+offset
        return data[start:data.index(b'\0',start)].decode('ascii')
    # QNX's old SH linker emits R_SH_COPY for small imported font descriptors.
    # These are references copied by the loader, not embedded LVGL code/fonts.
    copies=set()
    for section in sections:
        if section[1]==4:
            for off in range(section[4],section[4]+section[5],12):
                address,info,addend=struct.unpack_from('<IIi',data,off)
                if info&255==162:copies.add(info>>8)
    needed=[];paths=[];defined=[]
    for section in sections:
        if section[1]==6:
            strings=sections[section[6]]
            for off in range(section[4],section[4]+section[5],8):
                tag,value=struct.unpack_from('<II',data,off)
                if tag==1:needed.append(string(strings,value))
                if tag in (15,29):paths+=string(strings,value).split(':')
        if section[1]==11:
            strings=sections[section[6]]
            for off in range(section[4],section[4]+section[5],16):
                name,value,size,info,other,index=struct.unpack_from('<IIIBBH',data,off)
                symbol=string(strings,name)
                if index and (off-section[4])//16 not in copies and (symbol.startswith('lv_') or symbol=='cicfw_lvgl_contract'):
                    defined.append(symbol)
    if soname not in needed or '/mnt/hbdebug/cicfw' not in paths or defined:
        raise ValueError('Renderer must consume CFW shared LVGL with explicit runtime path')

def verify_package(path):
    with zipfile.ZipFile(path) as z:
        names=z.namelist()
        if len(set(names))!=len(names) or set(names)!={PREFIX+p for p in REQUIRED}|{'receipt.json'}:
            raise ValueError('Package must contain only the independent app and receipt')
        receipt=json.loads(z.read('receipt.json'))
        if set(receipt['files'])!=REQUIRED:raise ValueError('Receipt does not cover every file')
        for name,expected in receipt['files'].items():
            data=z.read(PREFIX+name)
            if len(data)!=expected['bytes'] or hashlib.sha256(data).hexdigest()!=expected['sha256']:
                raise ValueError('Receipt hash/size mismatch: '+name)
        for name in ('n57_monitor.so','n57-render','n57-restore','n57-collect','n57-probe'):
            data=z.read(PREFIX+name)
            if data[:6]!=b'\x7fELF\x01\x01' or struct.unpack_from('<H',data,18)[0]!=42:
                raise ValueError('Not SH4 ELF32 little-endian: '+name)
            if struct.unpack_from('<H',data,16)[0]!=(3 if name.endswith('.so') else 2):
                raise ValueError('Unexpected ELF type: '+name)
        plugin=z.read(PREFIX+'plugin.ini').decode()
        metadata=plugin.splitlines()
        expected = {'id':'n57-monitor', 'name':'N57 Monitor', 'type':'native',
                    'lib':'n57_monitor.so', 'menu':'VehicleInformation', 'autostart':'0',
                    'version':receipt['version']}
        for key, value in expected.items():
            if [x for x in metadata if x.startswith(key+'=')] != [key+'='+value]:
                raise ValueError('Invalid N57 plugin field: '+key)
        if receipt.get('menu') != expected['menu']:
            raise ValueError('Receipt destination mismatch')
        framework_abi=receipt['dependencies']['cfw']['framework_abi']
        if f'min_framework={framework_abi}' not in metadata or 'type=native' not in metadata:
            raise ValueError('Missing mandatory CFW dependency')
        if receipt['dependencies']!=json.loads(z.read(PREFIX+'dependencies.lock.json')):
            raise ValueError('Dependency lock mismatch')
        if receipt['cfw']['lvgl_contract']!=receipt['dependencies']['lvgl']['contract']:
            raise ValueError('LVGL contract mismatch')
        verify_renderer_link(z.read(PREFIX+'n57-render'),receipt['dependencies']['lvgl']['soname'])
        if not receipt['cfw']['revision'] or receipt['cfw']['dirty_headers'] or receipt['cfw']['revision']!=receipt['dependencies']['cfw']['revision']:
            raise ValueError('Unpinned/dirty SDK')
    return receipt

if __name__=='__main__':
    r=verify_package(Path(sys.argv[1]))
    print('Package verified:',r['app'],r['version'],len(r['files']),'files; SH4; app only; no deploy')
