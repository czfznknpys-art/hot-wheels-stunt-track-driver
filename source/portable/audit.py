"""Check the portable source inventory and symbols without counting import jumps as C."""
import csv, re, subprocess, sys, tempfile, os, hashlib
from pathlib import Path
import pefile

root=Path(__file__).resolve().parents[1]
os.chdir(root)
if not __debug__:raise SystemExit('Enable assertions')
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
image=pefile.PE(data=exe,fast_load=True)
def records(path):
    with open(path) as f:return list(csv.DictReader(f,delimiter='\t'))
rows=records('coverage.tsv')
addresses={r['address'] for r in rows}
assert len(rows)==len(addresses)==864 and addresses=={r['address'] for r in records('functions.tsv')}
byaddr={int(r['address'],16):r for r in rows}
aliases={0x43402a:0x436ba0,0x43402f:0x436cb5,0x434448:0x437b82}
for addr,target in aliases.items():
    raw=image.get_data(addr-image.OPTIONAL_HEADER.ImageBase,5)
    assert raw[0]==0xe9 and addr+5+int.from_bytes(raw[1:],'little',signed=True)==target
    assert byaddr[addr]['module']=='recovery/abi/runtime'
with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(['make','-s','-j2','-f','portable/Makefile','models','OUT='+tmp,'CFLAGS=-O0 -Werror -pedantic'],check=True)
    symbols={}
    out=csv.writer(sys.stdout,delimiter='\t',lineterminator='\n')
    out.writerow(['address','module','C function','mapping','original evidence'])
    count=0
    for row in rows:
        if not row['module']:continue
        a=int(row['address'],16)
        src=byaddr[aliases.get(a,a)]
        mod=src['module']
        if mod not in symbols:
            obj=Path(tmp)/'obj'/(mod+'.o')
            ls=subprocess.check_output(['nm','--defined-only',obj],text=True)
            symbols[mod]={l.split()[2] for l in ls.splitlines() if len(l.split())==3 and l.split()[1] in ('t','T')}
        if src['routine'] not in symbols[mod]:raise ValueError((mod,src['routine']))
        out.writerow([row['address'],mod+'.c',src['routine'],'tail jump' if a in aliases else 'C model',row['evidence']])
        count+=1
    assert count==791
