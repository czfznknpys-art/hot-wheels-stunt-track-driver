"""Run comparison tests with the linked portable models against the English disc."""
from pathlib import Path
import concurrent.futures, csv, hashlib, io, os, subprocess, sys, tempfile
import pycdlib

def run_tests(iso, work):
    exe=work/'STUNT.EXE'
    disc=pycdlib.PyCdlib()
    disc.open(str(iso))
    disc.get_file_from_iso(str(exe),iso_path='/SETUP/HOT98/STUNT.EXE;1')
    disc.close()
    assert hashlib.sha256(exe.read_bytes()).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
    lib=work/'portable.so'
    from recovery.build import build
    build(lib)
    subprocess.run([sys.executable,'race/score_check.py',exe,lib],check=True)
    print('x86 versus hand-written modules',flush=True)
    def check(case):
        path, *args=case
        return subprocess.check_output([sys.executable,path,*args],text=True)
    cases=[('race/check.py',exe,lib), ('tracks/check_compile.py',exe,lib)]
    cases.extend([('tracks/check.py',exe,lib), ('stream/check_live.py',iso)])
    cases.extend((name+'/check.py',exe) for name in ['devices','dispatch','controls','platform','display','scenes','driver','tuning','championship','mathlib','winmedia','carmath','runtime','menusfx','trackio'])
    cases.extend((name+'/verify.py',iso) for name in ['assets','sprites','palette'])
    cases.extend((name+'/check.py',iso) for name in ['audio','models','persistence','stream','garage'])
    cases.append(('replay/check.py',exe,lib,iso))

    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        for case,result in zip(cases,pool.map(check,cases)):
            if case[0]=='replay/check.py':
                backend='x86'
                assert result==Path('replay/expected.txt').read_text(),(backend,result)
                print('Replay versus',backend,flush=True)
            print(case[0],result,flush=True)
    for module in ('video','loop','input','times','menu'):
        subprocess.run([sys.executable,'check_'+module+'.py',exe,lib],check=True)
    expected=list(csv.DictReader(Path('disc-results.tsv').read_text().splitlines(),delimiter='\t'))
    assert len(expected)==10 and sum(int(r['frames']) for r in expected)==18261
    def test(row):
        output=subprocess.check_output([sys.executable,'check.py',iso,lib,row['file']],text=True)
        result=list(csv.DictReader(io.StringIO(output),delimiter='\t'))
        assert result==[row], (result,row)
        print(row['file'],row['frames'],'sequential,',row['seeks'],'reverse',flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(test,expected))
    print('All component comparisons passed')

if __name__=='__main__':
    if not __debug__ or os.environ.get('PYTHONOPTIMIZE'):
        raise SystemExit('Assertions must be enabled')
    iso=Path(sys.argv[1]).resolve()
    os.chdir(Path(__file__).resolve().parent)
    with tempfile.TemporaryDirectory() as d:
        run_tests(iso,Path(d))
