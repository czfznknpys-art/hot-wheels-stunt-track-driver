"""Run additional isolated comparisons against the original English program."""
import subprocess,sys,tempfile,os
from pathlib import Path
root=Path(__file__).resolve().parents[1]
exe,data=map(lambda a:Path(a).resolve(),sys.argv[1:3])
if not __debug__ or os.environ.get('PYTHONOPTIMIZE'):raise SystemExit('Enable assertions')
for name in 'crt early imports late mid render results screens sound sysio tail'.split():
    folder=root/'recovery'/name
    print(name,flush=True)
    cmd=['sh','run.sh'] if (folder/'run.sh').exists() else [sys.executable,'check.py']
    subprocess.run([*cmd,exe,data/'DATA'],cwd=folder,check=True)
with tempfile.TemporaryDirectory() as tmp:
    lib=Path(tmp)/'reference.so'
    subprocess.run([sys.executable,'recovery/build.py',lib],cwd=root,check=True)
    subprocess.run([sys.executable,'division/check.py',exe,lib],cwd=root,check=True)
for name in ('pose','particles'):
    subprocess.run([sys.executable,'portable/tests/'+name+'.py',exe,data],cwd=root,check=True)
subprocess.run([sys.executable,'persistence/check_profile.py',data],cwd=root,check=True)
