"""Run both complete game replays with disposable profiles and compare their output."""
import argparse
import hashlib
import shutil
import subprocess
import tempfile
from pathlib import Path

def run():
    parser=argparse.ArgumentParser()
    parser.add_argument('data',type=Path,help='Prepared STUNT directory')
    parser.add_argument('out',type=Path,help='Directory of replay and replay.js')
    parser.add_argument('--vita',type=Path,help='Optional replay test result folder from Vita3K')
    parser.add_argument('--media',action='store_true',help='compare cumulative frame and audio hashes from the media test build')
    args=parser.parse_args()
    namebase='media' if args.media else 'replay' 
    src=args.data.resolve()
    out=args.out.resolve()
    with tempfile.TemporaryDirectory() as d:
        paths=[]
        for name,cmd in [('host',[out/namebase]),('wasm',['node',out/(namebase+'.js')])]:
            target=Path(d)/name
            paths.append(target)
            (target/'SAVES').mkdir(parents=True)
            for folder in ('DATA','MENUDATA'):
                (target/folder).symlink_to(src/folder,target_is_directory=True)
            for file in (src/'SAVES').glob('*.DAT'):
                shutil.copyfile(file,target/'SAVES'/file.name)
            for file in (Path(__file__).resolve().parents[1]/'vita/tests').glob('stage*.bin'):
                shutil.copyfile(file,target/file.name)
            subprocess.run(cmd,check=True,cwd=target)
        if args.vita:
            paths.append(args.vita)
        files=['REPLAY.TXT']+[f'SAVES/PROFILE{i}.VIT' for i in range(2)]+[f'SAVES/TRACK{i}.VIT' for i in range(4)]
        if args.media:
            a,b=[(path/'MEDIA.TSV').read_bytes() for path in paths[:2]]
            if a!=b or not a:
                first=next(((x,y) for x,y in zip(a.splitlines(),b.splitlines()) if x!=y),None)
                raise SystemExit(f'Media mismatch, lengths {len(a)} and {len(b)}, first {first}')
            print(len(a.splitlines()),'media ticks',hashlib.sha256(a).hexdigest())
        for file in files:
            result=(paths[0]/file).read_bytes()
            if not result or any((path/file).read_bytes()!=result for path in paths[1:]):
                raise SystemExit('Mismatch in '+file)
            print(hashlib.sha256(result).hexdigest(),file)
        log=(paths[0]/'REPLAY.TXT').read_text()
        if 'FAIL' in log or not log.strip().endswith('PASS'):
            raise SystemExit(log)
        print(log,end='')
        print('Identical logs and six saved files across',len(paths),'targets')
if __name__=='__main__':
    run()
