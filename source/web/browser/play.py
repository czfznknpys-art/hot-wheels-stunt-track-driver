"""Serve the web player and prepared local assets on loopback only."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import json
import shutil
import sys
import webbrowser

root = Path(__file__).resolve().parent
data = Path(sys.argv[1]) if len(sys.argv)>1 else Path.home()/'Library/Application Support/StuntTrackDriver'
address = '127.0.0.1:8197'
files = {'/'+name:root/name for name in (
    'index.html', 'layout.css', 'layout.js', 'worker.js', 'game.js', 'game.wasm',
    'icon.png', 'app.webmanifest')}
assets = {}
for directory in ('DATA','MENUDATA','SAVES'):
    for path in (data/directory).glob('*'):
        if path.is_symlink() or not path.is_file() or path.name.startswith('.'):
            continue
        if directory=='SAVES' and path.suffix.upper() not in ('.DAT','.VIT','.BAK'):
            continue
        key = '/assets/'+str(len(assets))
        files[key] = path
        assets[key[1:]] = [directory+'/'+path.name.upper(), path.stat().st_size]
manifest = json.dumps(dict(profile=data.name, assets=assets)).encode()

class Player(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    disable_nagle_algorithm = True

    def log_message(self, *args):
        pass

    def do_GET(self):
        if self.headers.get('Host') != address or self.headers.get('Sec-Fetch-Site')=='cross-site':
            return self.send_error(403)
        key = self.path.split('?')[0]
        if key=='/':
            key='/index.html'
        path = files.get(key)
        if key=='/assets.json':
            if not assets:
                return self.send_error(404)
            length = len(manifest)
            mime = 'application/json'
        elif path and path.is_file():
            length = path.stat().st_size
            mime = {'.js':'text/javascript','.html':'text/html','.css':'text/css',
                    '.wasm':'application/wasm','.png':'image/png',
                    '.webmanifest':'application/manifest+json'}.get(path.suffix,'application/octet-stream')
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header('Content-Type',mime)
        self.send_header('Content-Length',str(length))
        self.send_header('Cross-Origin-Resource-Policy','same-origin')
        self.send_header('Cache-Control','no-store')
        self.end_headers()
        if key=='/assets.json':
            self.wfile.write(manifest)
        else:
            with path.open('rb') as stream:
                shutil.copyfileobj(stream,self.wfile)

if __name__=='__main__':
    with ThreadingHTTPServer(('127.0.0.1',8197),Player) as server:
        print('http://'+address+'/',flush=True)
        webbrowser.open('http://'+address+'/')
        server.serve_forever()
