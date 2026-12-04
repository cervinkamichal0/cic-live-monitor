"""Verify app-only package contents, receipt, checksums and target ELF files."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import zipfile

REQUIRED={'plugin.ini','n57_monitor.so','n57-render','n57-collect','n57-probe',
          'LVGL-LICENCE.txt','dependencies.lock.json','README.md','n57-d73-ident.profile'}
PREFIX='plugins/n57-monitor/'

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
        for name in ('n57_monitor.so','n57-render','n57-collect','n57-probe'):
            data=z.read(PREFIX+name)
            if data[:6]!=b'\x7fELF\x01\x01' or struct.unpack_from('<H',data,18)[0]!=42:
                raise ValueError('Not SH4 ELF32 little-endian: '+name)
            if struct.unpack_from('<H',data,16)[0]!=(3 if name.endswith('.so') else 2):
                raise ValueError('Unexpected ELF type: '+name)
        plugin=z.read(PREFIX+'plugin.ini').decode()
        if 'min_framework=3' not in plugin or 'type=native' not in plugin:raise ValueError('Missing mandatory CFW dependency')
        if receipt['dependencies']!=json.loads(z.read(PREFIX+'dependencies.lock.json')):
            raise ValueError('Dependency lock mismatch')
        if not receipt['cfw']['revision'] or receipt['cfw']['dirty_headers'] or receipt['cfw']['revision']!=receipt['dependencies']['cfw']['revision']:
            raise ValueError('Unpinned/dirty SDK')
    return receipt

if __name__=='__main__':
    r=verify_package(Path(sys.argv[1]))
    print('Package verified:',r['app'],r['version'],len(r['files']),'files; SH4; app only; no deploy')
