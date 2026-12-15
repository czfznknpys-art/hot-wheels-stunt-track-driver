"""Build the portable behavioral models, separate from the 32-bit link check."""
import os, subprocess, sys
from pathlib import Path

def build(out):
    root=Path(__file__).resolve().parents[1]
    core=sorted(root.glob('*.c'))+sorted(p for p in root.glob('*/*.c')
            if p.parent.name!='lift' and p.name!='fixture.c')
    models=sorted(p for p in (root/'recovery').glob('*/*.c') if p.parent.name!='abi' or p.name=='hooks.c')
    subprocess.run([os.environ.get('CC','cc'),'-O2','-std=c11','-Wall','-Wextra','-Werror',
                    '-pedantic','-ffp-contract=off','-fPIC','-shared',*core,*models,
                    '-lm','-Wl,-z,defs','-o',out],check=True)
    print('Portable library linked from',len(core)+len(models),'C files',flush=True)

if __name__=='__main__':
    build(Path(sys.argv[1]).resolve())
