"""Single-player web host for the shared C game. Pass a prepared STUNT directory."""
import asyncio
import ctypes as C
import io
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
from collections import deque
from aiohttp import web
from PIL import Image

ROOT=Path(__file__).resolve().parent
build=tempfile.TemporaryDirectory()
subprocess.run(['make','-C',str(ROOT.parent/'vita'),'OUT='+build.name,'web'],check=True)
lib=C.CDLL(build.name+'/web.so')
lib.web_open.argtypes=[C.c_char_p]
lib.web_tick.argtypes=[C.c_int]*5
lib.web_pixels.restype=lib.web_audio.restype=C.c_void_p
data=os.fsencode(Path(sys.argv[1]).resolve())
if not lib.web_open(data):
    raise SystemExit('Expected prepared STUNT directory with DATA, MENUDATA and SAVES')

keys=dict(up=1,w=1,front=4096,down=2,s=2,back=8192,left=4,a=4,right=8,d=8,
          enter=16,escape=32,p=64,space=64,z=256,q=256,x=512,e=512,r=0)
drive_keys=frozenset("left right up down w a s d z x q e front back".split())
active=None
page=10
last_image=None

async def home(request):
    return web.FileResponse(ROOT/'index.html',headers={'Cache-Control':'no-store'})

def frame(held,event,force):
    global page,last_image
    key,x,y=event
    pressed=keys.get(key,0)
    if page==5 and key=='z':pressed=1024
    if page==5 and key=='enter':pressed=16
    if page==2 and key=='x':pressed=2048
    if page==6 and key=='enter':pressed=0
    mask=0
    for k in held:mask|=keys[k]
    state=lib.web_tick(mask|pressed,pressed,x,y,int(key=='r'))
    prior=page
    page=state&255
    # Keep the fixed 30 Hz mixer running during menus. Send static art only on change.
    jpeg=b''
    if force or event!=('',-1,-1) or page!=prior or page in (3,6,8,9,10,13):
        pixels=C.string_at(lib.web_pixels(),960*540*4)
        image=Image.frombytes('RGB',(720,540),pixels,'raw','RGBX',960*4,1)
        f=io.BytesIO()
        image.save(f,'JPEG',quality=80 if page in (6,9,10) else 90,subsampling=2 if page in (6,9,10) else 0)
        jpeg=f.getvalue()
        if not force and jpeg==last_image:jpeg=b''
        else:last_image=jpeg
    sound=C.string_at(lib.web_audio(),3200 if state & (1<<25) else 6400) if page!=7 else b''
    return struct.pack('<II',len(sound),state)+sound+jpeg

async def live(request):
    global active
    ws=web.WebSocketResponse(max_msg_size=128,heartbeat=20,compress=False)
    await ws.prepare(request)
    old,active=active,ws
    if old:await old.close()
    held=set()
    events=deque(maxlen=24)
    pulses=set()
    pending=0
    async def reader():
        nonlocal pending
        async for msg in ws:
            if msg.type!=web.WSMsgType.TEXT:continue
            k=msg.data
            if k=='ack':pending=max(0,pending-1)
            elif k=='blur':
                events.clear()
                pulses.clear()
                held.clear()
                if page==6:events.append(('p',-1,-1))
            elif k.startswith('tap '):
                parts=k.split()
                if len(parts)==3 and all(v.isdecimal() for v in parts[1:]):
                    x,y=map(int,parts[1:])
                    if x<640 and y<480:events.append(('',x,y))
            elif k.startswith('-'):held.discard(k[1:])
            elif k in keys and k not in held:
                held.add(k)
                # Keep short taps, but never replay a backlog of stale turns.
                if page==6 and k in drive_keys:pulses.add(k)
                else:events.append((k,-1,-1))
    task=asyncio.create_task(reader())
    due=time.monotonic()
    rate=30
    first=True
    try:
        while not task.done() and active is ws and not ws.closed:
            if pending<6 and (page!=7 or events or first):
                packet=frame(held|pulses,events.popleft() if events else ('',-1,-1),first)
                pulses.clear()
                first=False
                pending+=1
                rate=60 if packet[7]&2 else 30
                await ws.send_bytes(packet)
            due=max(due+1/rate,time.monotonic()-.04)
            await asyncio.sleep(max(.001,due-time.monotonic()))
    except ConnectionResetError:
        pass
    finally:
        task.cancel()
        if active is ws:
            active=None
            if page==6:frame(set(),('p',-1,-1),False)
    return ws

async def local_client(request):
    name=request.match_info.get('name') or 'index.html'
    if name not in ('index.html','game.js','game.wasm','worker.js'):
        raise web.HTTPNotFound()
    return web.FileResponse(Path(os.environ['STUNT_BROWSER'])/name,
                            headers={'Cache-Control':'no-cache'})

app=web.Application()
if os.environ.get('STUNT_BROWSER'):
    app.router.add_get('/portable/{name:.*}',local_client)
app.router.add_get('/',home)
app.router.add_get('/live',live)
web.run_app(app,host=os.getenv('HOST','0.0.0.0'),port=int(os.getenv('PORT','3000')))
