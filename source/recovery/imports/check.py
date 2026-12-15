"""Independently link each import with GNU PE ld and compare its entry bytes."""
import csv
import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path
import pefile

here = Path(__file__).resolve().parent
source = here.parents[1]

def rows(path):
    with path.open() as f:
        yield from csv.DictReader(f, delimiter='\t')

def run(*args):
    subprocess.run(args, cwd=work, check=True, input=b'')

if not __debug__:
    raise SystemExit('Enable assertions')
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
original = pefile.PE(data=exe)
imports = {imp.address:(dll.dll.decode(), imp.name.decode())
           for dll in original.DIRECTORY_ENTRY_IMPORT for imp in dll.imports}
base = original.OPTIONAL_HEADER.ImageBase
labels = {int(r['address'],16):r for r in rows(source/'functions.tsv')}
seen = set()
with tempfile.TemporaryDirectory() as d:
    work = Path(d)
    run('as','--32','-o','empty.o','-')
    run('objcopy','-O','pe-i386','empty.o','input.obj')
    for row in rows(here/'bindings.tsv'):
        addr, slot = (int(row[k],16) for k in ('address','slot'))
        dll, name = imports[slot]
        assert slot not in seen and (dll,name) == (row['dll'],row['name'])
        assert labels[addr]['name'] == name and int(labels[addr]['bytes']) == 6
        seen.add(slot)
        (work/'import.def').write_text(f'IMPORTS\n{name}={dll}.{name}\n')
        # One import descriptor and its terminator, followed by two ILT words.
        idata = slot - (2*20 + 2*4)
        run('ld','-mi386pe','--section-alignment','4','--file-alignment','4',
            '--section-start',f'.idata={idata:#x}', '-e','_'+name,'-u','_'+name,
            'input.obj','import.def','-o','linked.exe')
        # GNU ld uses compact section alignment for these isolated link tests.
        report = subprocess.check_output(['objdump','-p','linked.exe'],cwd=work,text=True)
        assert 'DLL Name: '+dll+'\n' in report
        assert any(line.split() and line.split()[0] == f'{slot-base:08x}'
                   and line.split()[-1] == name for line in report.splitlines())
        run('objcopy','-O','binary','-j','.text','linked.exe','code.bin')
        code = (work/'code.bin').read_bytes()
        assert code[:6] == original.get_data(addr-base,6), name
assert seen == set(imports) and len(seen) == 73
print(f'{len(seen)} PE import jumps independently linked and byte-compared, {len(seen)*6} bytes')
