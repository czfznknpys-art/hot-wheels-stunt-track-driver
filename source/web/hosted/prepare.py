import subprocess
from ctypes import CDLL, create_string_buffer
from ctypes.util import find_library
lz4=CDLL(find_library('lz4') or 'liblz4.dylib')
def pack(data):
    buf=create_string_buffer(len(data))
    n=lz4.LZ4_compress_default(data,buf,len(data),len(data)-1)
    return buf.raw[:n] if n else data
from pathlib import Path
import hashlib, json, shutil, sys
src=Path(sys.argv[1])
out=Path(sys.argv[3])
out.mkdir(parents=True,exist_ok=True)
for name in ['index.html','worker.js','layout.css','layout.js','app.webmanifest','icon.png','game.wasm','game.js']:
    shutil.copyfile(Path('build/browser')/name,out/name)
assets={}
(out/'media').mkdir(exist_ok=True)
for row in (src/'SHA256SUMS').read_text().splitlines():
    checksum,name=row.split(None,1)
    parts=name.split('/')
    if len(parts)!=2 or parts[0] not in ('MENUDATA','DATA','SAVES'):continue
    if parts[0]=='SAVES' and not name.endswith('.DAT'):continue
    if not (src/name).resolve().is_relative_to(src.resolve()):
        raise ValueError('Unexpected path in manifest')
    data=(src/name).read_bytes()
    if hashlib.sha256(data).hexdigest()!=checksum:
        raise ValueError('Modified game file '+name)
    if name.endswith(".JAM") and name not in ("DATA/GARG.JAM","DATA/INTRO.JAM","DATA/WIN.JAM"):
        data=subprocess.run([sys.argv[2]],input=data,stdout=subprocess.PIPE,check=True).stdout
    url='media/'+str(len(assets))+'-'+checksum[:12]
    assets[url]=[name,len(data)]
    if name.endswith('.JAM'):
        chunk=4194304
        for i in range(0,len(data),chunk):
            (out/(url+'-'+str(i//chunk))).write_bytes(pack(data[i:i+chunk]))
    else:
        (out/url).write_bytes(data)
(out/'assets.json').write_text(json.dumps(dict(profile='StuntTrackDriver',assets=assets)))
