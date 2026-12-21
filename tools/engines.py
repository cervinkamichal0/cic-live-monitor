"""Export only the common read definitions and ECU selectors for the C collector."""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def generate():
    data = ROOT / 'private/series-ef'
    mappings = []
    definitions = []
    keys = {}
    for item in sorted(json.loads((data/'coverage.json').read_text(encoding='utf8')),key=lambda x:x['ecu']):
        ecu = item['ecu']
        if not item.get('signals'):
            continue
        if not re.fullmatch('[A-Z0-9_]{1,24}',ecu):
            raise ValueError(ecu)
        lines = (data/'profiles'/(ecu+'.profile')).read_text(encoding='ascii').splitlines()
        if 'verified 0' not in lines or 'name '+ecu not in lines:
            raise ValueError(ecu)
        definitions.append('static const char ef_'+ecu+'[] =')
        for line in lines:
            if line.split()[0] not in {'N57PROFILE','name','target','tester','verified','reference',
                                       'provenance','job','step','bit','value'}:
                if line=='evidence offline-bench-only':continue
                raise ValueError(line)
            definitions.append(' '+json.dumps(line+'\n'))
        definitions[-1]+=';'
        for row in item['identifiers']:
            addr=int(row['address'],16)
            kwp=int(row['protocol']=='KWP')
            key=(addr,kwp,int(row['diag'],16),row['variant'])
            if keys.setdefault(key,ecu)!=ecu:raise ValueError(key)
            family='/'.join(dict.fromkeys(re.findall(r'(?<![A-Z0-9])[MNBS][0-9]{2}(?![0-9])',row['name'])))
            diesel=int('diesel' in row['name'].lower())
            mappings.append(' {0x%x,%d,0x%x,"%s","%s",%d,"%s",ef_%s},'%(*key,ecu,diesel,family,ecu))
    if len(set(keys.values()))<85:raise ValueError('Incomplete engine set')
    (ROOT/'profiles/ef.inc').write_text('\n'.join(definitions+['static const EngineDef engines[]={']+
                                                  sorted(set(mappings))+['};','']),encoding='ascii')


if __name__=='__main__':
    generate()
