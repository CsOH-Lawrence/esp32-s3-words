"""Independent content and packed-library validation, no device access."""
from pathlib import Path
import json,re,struct,zlib
from collections import Counter
root=Path(__file__).resolve().parents[1]
d=json.loads((root/'data/science/library.json').read_text('utf-8'))
assert len(d['elements'])==118 and len(d['formulas'])==36
assert len({(e['row'],e['col']) for e in d['elements']})==118
assert [e['z'] for e in d['elements']]==list(range(1,119))
assert d['elements'][28]['shells']==[2,8,18,1]  # Cu exception to simple filling order
assert d['elements'][23]['shells']==[2,8,13,1]  # Cr
assert '6.94' in d['elements'][2]['fields'][1]
assert '没有标准原子量' in d['elements'][42]['fields'][1]
assert d['elements'][117]['official_name']=='鿫'
assert '[294]' in d['elements'][117]['fields'][1]
assert '尚无可靠的直接测量' in d['elements'][117]['fields'][0]
for e in d['elements']:assert sum(e['shells'])==e['z'] and all(e['fields'])
def compound(s):
    if '*' in s:
        total=Counter()
        for component in s.split('*'):
            m=re.fullmatch(r'(\d+)?(.+)',component);factor=int(m[1] or 1)
            total.update({k:v*factor for k,v in compound(m[2]).items()})
        return total
    s=s.replace('[','(').replace(']',')')
    tokens=re.findall(r'[A-Z][a-z]?|\d+|[()]',s)
    assert ''.join(tokens)==s,s
    stack=[Counter()];i=0
    while i<len(tokens):
        t=tokens[i];i+=1
        if t=='(':stack.append(Counter());continue
        if t==')':part=stack.pop()
        else:assert t[0].isupper();part=Counter({t:1})
        n=1
        if i<len(tokens) and tokens[i].isdigit():n=int(tokens[i]);i+=1
        stack[-1].update({k:v*n for k,v in part.items()})
    assert len(stack)==1
    return stack[0]
def side(s):
    result=Counter()
    for term in s.split('+'):
        term=term.strip();m=re.match(r'(\d+)?(.*)',term);n=int(m[1] or 1)
        result.update({k:v*n for k,v in compound(m[2]).items()})
    return result
for r in d['reactions']:
    a,b=re.split(r'<=>|->',r['equation']);assert side(a)==side(b),r['equation']
    assert r['condition'] and r['explain']
    present=set(side(a))|set(side(b))
    symbols={e['z']:e['symbol'] for e in d['elements']}
    assert all(symbols[z] in present for z in r['elements']),r['equation']

chem=d['chemistry'];compounds=chem['compounds'];source_ids={s['id'] for s in chem['sources']}
symbol_numbers={e['symbol']:e['z'] for e in d['elements']}
assert len(d['reactions'])>=90
for formula,entry in compounds.items():
    assert {symbol_numbers[s] for s in compound(formula)}==set(entry['elements']),formula
    assert entry['solubility'] and entry['name'] and set(entry['source_ids'])<=source_ids,formula
for z in set(range(1,83))-{43,61}:
    entries=chem['element_compounds'].get(str(z),[])
    assert len(entries)>=2 or str(z) in chem['exceptions'],z
    assert len(entries)==len(set(entries))
    for formula in entries:assert z in compounds[formula]['elements'],(z,formula)
for formula,label in {'CaSO4':'微溶','Ca(OH)2':'微溶','Na2CO3':'易溶','BaSO4':'难溶'}.items():
    assert compounds[formula]['solubility']==label,(formula,compounds[formula])
for reaction in d['reactions']:
    assert set(reaction['source_ids'])<=source_ids
    for term in re.split(r'\+|<=>|->',reaction['equation']):
        formula=re.sub(r'^\d+','',term.strip())
        if len(compound(formula))>1:assert formula in compounds,formula
p=root/'examples/esp-idf/03_esp-brookesia/components/brookesia_app_science/data/science.sci'
b=p.read_bytes();magic,version,count,total,dc,dr=struct.unpack('<4sIIIII',b[:24])
assert magic==b'SCI2' and version==2 and count==154 and total==len(b)
dic=zlib.decompress(b[24+count*12:24+count*12+dc]);assert len(dic)==dr
for i in range(count):
    off,c,r=struct.unpack('<III',b[24+i*12:36+i*12]);de=zlib.decompressobj(zdict=dic);raw=de.decompress(b[off:off+c])+de.flush()
    assert len(raw)==r and de.eof and not de.unused_data
    assert 0<r<=131072 and 0<c<=65536
    fields=raw.decode('utf-8').split('\x1f')
    expected=([d['formulas'][i][k] for k in ['variables','notes','example']] if i<36 else d['elements'][i-36]['fields'])
    assert fields==expected
print(f'PASS: {len(d["reactions"])} atom-balanced reactions; {len(compounds)} annotated compounds; stable-element coverage with documented exceptions; four requested solubility labels; 118 configurations; 154 SCI2 records')
