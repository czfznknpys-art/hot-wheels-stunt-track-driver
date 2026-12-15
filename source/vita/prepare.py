"""Prepare a fresh ux0:data/STUNT directory using the owner's verified English disc."""
import argparse, hashlib, shutil, tempfile, zipfile
from pathlib import Path
import pycdlib
from garage_data import extract_garage
ROOT='/SETUP/HOT98/'
EXE='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
def extract(iso,out):
    disc=pycdlib.PyCdlib()
    disc.open(str(iso))
    try:
        with disc.open_file_from_iso(iso_path=ROOT+'STUNT.EXE;1') as f:
            exe_bytes=f.read()
            if hashlib.sha256(exe_bytes).hexdigest()!=EXE:
                raise ValueError('Unexpected STUNT.EXE version')
        entries=[]
        for directory,dirs,files in disc.walk(iso_path=ROOT.rstrip('/')):
            if not directory.startswith(ROOT):continue
            folder=Path(directory[len(ROOT):])
            if not folder.parts or folder.parts[0] not in ('DATA','MENUDATA','SAVES'):continue
            for name in files:
                path=folder/name.split(';')[0]
                if path.is_absolute() or '..' in path.parts:raise ValueError(path)
                dest=out/path
                dest.parent.mkdir(parents=True,exist_ok=True)
                h=hashlib.sha256()
                with disc.open_file_from_iso(iso_path=directory+'/'+name) as src,dest.open('xb') as dst:
                    while chunk:=src.read(1048576):
                        dst.write(chunk)
                        h.update(chunk)
                entries.append(f'{h.hexdigest()}  {path.as_posix()}')
        if len(entries)!=244:raise ValueError(f'Expected 244 asset files, got {len(entries)}')
        entries.append(extract_garage(exe_bytes,out))
        (out/'SHA256SUMS').write_text('\n'.join(sorted(entries))+'\n')
        print(len(entries),'files extracted')
    finally:disc.close()
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('disc',type=Path)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    if a.output.exists():p.error('Choose a new directory to preserve any existing saves')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=a.output.parent) as temp:
        tmp=Path(temp)
        iso=a.disc
        if zipfile.is_zipfile(iso):
            with zipfile.ZipFile(iso) as z:
                member,=[m for m in z.namelist() if m.lower().endswith('.iso')]
                iso=tmp/'disc.iso'
                with z.open(member) as src,iso.open('xb') as dst:shutil.copyfileobj(src,dst)
        extract(iso,tmp/'data')
        (tmp/'data').rename(a.output)
