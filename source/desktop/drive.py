"""Desktop host for the supplied English game disc."""
import ctypes as C,sys,os,tempfile,subprocess,hashlib,zipfile,shutil
from pathlib import Path
import pycdlib
import pygame as pg
ROOT=Path(__file__).resolve().parent
TRACKS=['HOUS','TOYS','ATRI','ATIC','SAND','BASE','WIRE']
NAMES=['HOUSE','TOYS','ATRIUM','ATTIC','SAND','BASEMENT','WIRE']
WHITE=(255,250,235)
GOLD=(255,203,42)
INK=(9,16,30)
ORANGE=(241,69,17)
FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def build():
    if getattr(sys,'frozen',False):return C.CDLL(str(ROOT/'drive.so'))
    units='desktop/game driver/camera models/models models/raster models/live assets/assets tracks/tracks jam race/race audio/audio stream/stream stream/live tuning/tuning'.split()
    with tempfile.TemporaryDirectory() as d:
        lib=Path(d)/'drive.so'
        subprocess.run(['cc','-std=c11','-O2','-fPIC','-shared',*(f'{u}.c' for u in units),'-lm','-Wl,-z,defs','-o',lib],cwd=ROOT.parent,check=True)
        return C.CDLL(str(lib))
def clock(ms):return f'{ms//60000}:{ms//1000%60:02d}.{ms%1000//10:02d}'
class Game:
    def __init__(self,path):
        pg.font.init()
        self.lib=build()
        ptr,num,length=C.c_void_p,C.c_int,C.c_size_t
        self.lib.game_view.argtypes=[ptr,ptr]
        self.lib.game_open.argtypes=[num,num,ptr,length,ptr,length]
        self.lib.live_init.argtypes=[ptr,length,ptr,length]
        self.lib.live_bank.argtypes=[ptr,length]
        self.lib.live_render.argtypes=[ptr,length]
        self.lib.car_load.argtypes=[C.c_char_p,ptr,C.c_uint,ptr,C.c_uint]
        self.lib.car_draw.argtypes=[ptr]+[num]*8
        for n in ['game_view','car_draw','live_close','live_render','car_camera_reset']:getattr(self.lib,n).restype=None
        self.disc=pycdlib.PyCdlib()
        self.disc.open(str(path))
        exe=self.file('../STUNT.EXE')
        if hashlib.sha256(exe).hexdigest()!='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850':raise ValueError('Expected English STUNT.EXE')
        self.screen=pg.Surface((640,480),depth=32)
        self.back=bytearray(320*240*3)
        self.layer=bytearray(640*480*4)
        self.overlay=pg.image.frombuffer(self.layer,(640,480),'RGBA')
        self.frame=pg.image.frombuffer(self.back,(320,240),'RGB')
        self.fonts={}
        self.best={}
        self.info=(C.c_int*15)()
        self.track=0
        self.car=1
        self.mode='select'
        self.keys=set()
        self.sound=True
        self.load()
    def file(self,name):
        folder='/SETUP/HOT98/' if name.startswith('../') else '/SETUP/HOT98/DATA/'
        with self.disc.open_file_from_iso(iso_path=folder+name.removeprefix('../')+';1') as f:return f.read()
    def load(self):
        t=TRACKS[self.track]
        self.dat=self.file(t+'.DAT')
        self.jam=self.file(t+'.JAM')
        self.music=self.file(t+'.SIG')
        self.bank=self.file(t+'.TID')
        self.model()
    def model(self):
        name='CAR%02d'%self.car
        bmp=self.file(name+'.BMP')
        mmd=self.file(name+'.MMD')
        if not self.lib.car_load((name+'.MMD').encode(),bmp,len(bmp),mmd,len(mmd)):raise RuntimeError(name)
        self.motor=self.file(name+'.TID')
        self.reset()
    def reset(self):
        if not self.lib.game_open(self.track+1,self.car,self.jam,len(self.jam),self.dat,len(self.dat)):raise RuntimeError('track')
        self.lib.car_camera_reset()
        self.view()
        self.accum=0
        self.delay=60
        self.elapsed=0
        self.mode='select'
    def view(self):
        self.lib.game_view(C.byref(C.c_char.from_buffer(self.back)),self.info)
    def start(self):
        self.reset()
        if not self.lib.live_init(self.music,len(self.music),self.bank,len(self.bank)):raise RuntimeError('audio bank')
        for bank in (self.motor,self.file('MENU.TID')):
            self.lib.live_bank(bank,len(bank))
        self.mode='drive'
    def press(self,key):
        if key in self.keys:return
        self.keys.add(key)
        if key=='m':self.sound=not self.sound
        if key=='escape':self.reset()
        elif key=='r':self.start()
        elif key=='p' and self.mode in ('drive','pause'):self.mode='drive' if self.mode=='pause' else 'pause'
        elif self.mode=='select' and key in ('left','right','a','d'):
            self.track=(self.track+(1 if key in ('right','d') else -1))%7
            self.load()
        elif self.mode=='select' and key in ('up','down','w','s'):
            self.car=(self.car-1+(1 if key in ('up','w') else -1))%12+1
            self.model()
        elif key in ('enter','space','return') and self.mode!='drive':
            if self.mode=='pause':self.mode='drive'
            elif self.mode=='end':self.reset()
            else:self.start()
    def tick(self,ms):
        if self.mode!='drive':return
        self.accum+=min(120,ms)
        bits=sum(v for v,ks in [(1,['left','a']),(2,['up','w']),(4,['down','s']),(8,['right','d']),(16,['z','q']),(32,['x','e'])] if self.keys.intersection(ks))
        while self.accum>=self.delay:
            self.accum-=self.delay
            self.elapsed+=self.delay
            self.delay=self.lib.game_step(bits,self.elapsed)
            self.view()
            if self.delay<=0:
                if self.delay<0:raise RuntimeError('JAM read')
                self.mode='end'
                self.best[self.track]=min(self.info[8],self.best.get(self.track,10**7))
                break
    def audio(self,n):
        if self.mode!='drive' or not n:return b''
        samples=(C.c_int16*(2*n))()
        self.lib.live_render(samples,n)
        return bytes(samples) if self.sound else b''
    def label(self,t,x,y,size,color=WHITE,align='left'):
        if size not in self.fonts:self.fonts[size]=pg.font.Font(FONT if Path(FONT).exists() else None,size)
        s=self.fonts[size].render(t,True,color)
        r=s.get_rect()
        setattr(r,align,x)
        r.centery=y
        self.screen.blit(s,r)
    def draw(self):
        s=self.screen
        s.blit(pg.transform.scale(self.frame,(640,480)),(0,0))
        x,y,pitch,roll,yaw,speed,f,n,ms,crashes,tricks,crashed,air,target,points=self.info
        select=self.mode=='select'
        if select:
            x,y,pitch,roll,yaw,size=318,222,45,0,1370,300
            s.fill((175,175,175),special_flags=pg.BLEND_RGB_MULT)
        else:
            pitch+=130
            yaw=2048+yaw
            size=210
            y=max(60,min(416,y))
            x=max(45,min(595,x))
        self.overlay.fill((0,0,0,0))
        if air<28 or select:pg.draw.ellipse(self.overlay,(0,0,0,135),(x-size*3//8,y+size//6,size*3//4,size//8))
        self.lib.car_draw(C.byref(C.c_char.from_buffer(self.layer)),640,480,x,y,pitch,roll,yaw,size)
        s.blit(self.overlay,(0,0))
        if select:
            pg.draw.polygon(s,INK,[(0,0),(640,0),(640,75),(0,113)])
            pg.draw.polygon(s,ORANGE,[(0,113),(640,75),(640,81),(0,119)])
            self.label('HOT WHEELS',25,25,16,GOLD)
            self.label('STUNT TRACK DRIVER',22,65,33)
            self.label('QUICK RACE',612,30,15,WHITE,'right')
            pg.draw.polygon(s,INK,[(0,356),(640,321),(640,480),(0,480)])
            self.label('TRACK    %02d / 07'%(self.track+1),25,378,14,GOLD)
            self.label('<  '+NAMES[self.track]+'  >',22,410,23)
            self.label('CAR    %02d / 12'%self.car,305,378,14,GOLD)
            self.label('UP / DOWN',305,410,16)
            pg.draw.rect(s,ORANGE,(455,363,162,63),border_radius=6)
            self.label('ENTER   GO',536,394,21,WHITE,'centerx')
            self.label('LEFT / RIGHT   Track     •     UP / DOWN   Car     •     ENTER   Start',320,456,14,WHITE,'centerx')
        else:
            pg.draw.polygon(s,INK,[(0,0),(222,0),(197,59),(0,59)])
            pg.draw.polygon(s,INK,[(409,0),(640,0),(640,59),(433,59)])
            self.label(NAMES[self.track],14,17,14,GOLD)
            self.label(clock(ms),12,40,23)
            self.label('TRICKS  %02d'%tricks,620,17,14,GOLD,'right')
            self.label('CRASHES  %02d'%crashes,620,39,16,WHITE,'right')
            pg.draw.rect(s,INK,(0,448,640,32))
            self.label('%03d MPH'%speed,12,463,17)
            pg.draw.rect(s,(66,73,88),(131,460,435,7))
            pg.draw.rect(s,GOLD,(131,460,int(435*min(1,(f+1)/n)),7))
            self.label('%d%%'%(100*(f+1)/n),622,464,15,WHITE,'right')
            if crashed:self.label('CRASH!',320,111,36,GOLD,'centerx')
            if self.mode in ('pause','end'):
                pg.draw.rect(s,INK,(80,145,480,188),border_radius=12)
                self.label('PAUSED' if self.mode=='pause' else 'FINISH   '+clock(ms),320,197,33,GOLD,'centerx')
                self.label('P   Resume' if self.mode=='pause' else 'Best   '+clock(self.best[self.track]),320,248,21,WHITE,'centerx')
                self.label('R   Restart      ESC   Track select',320,293,17,WHITE,'centerx')
        return s
def native(iso,verify=False):
    pg.display.init()
    pg.display.set_caption('Stunt Track Driver • Desktop')
    win=pg.display.set_mode((960,720),pg.RESIZABLE)
    g=Game(iso)
    try:pg.mixer.init(44100,-16,2,512)
    except pg.error:pass
    timer=pg.time.Clock()
    steps=0
    while True:
        ms=timer.tick(60)
        if verify:
            if steps==0:
                for k in [pg.K_RETURN,pg.K_UP]:pg.event.post(pg.event.Event(pg.KEYDOWN,key=k))
            if steps==60:pg.event.post(pg.event.Event(pg.KEYDOWN,key=pg.K_RIGHT))
            if steps==78:pg.event.post(pg.event.Event(pg.KEYUP,key=pg.K_RIGHT))
            if steps==100:
                if g.mode!='drive' or g.info[6]<15 or not g.info[8]:raise RuntimeError('desktop input failed')
                print('SDL test passed',pg.display.get_driver(),g.info[6],g.info[8])
                return
            steps+=1
        for ev in pg.event.get():
            if ev.type==pg.QUIT:return
            if ev.type==pg.KEYDOWN:
                if ev.key==pg.K_F11:pg.display.toggle_fullscreen()
                else:g.press(pg.key.name(ev.key))
            if ev.type==pg.KEYUP:g.keys.discard(pg.key.name(ev.key))
            if ev.type==pg.WINDOWFOCUSLOST:
                g.keys.clear()
                if g.mode=='drive':g.mode='pause'
        g.tick(ms)
        if pg.mixer.get_init() and not pg.mixer.Channel(0).get_queue():
            data=g.audio(2205)
            if data:pg.mixer.Channel(0).queue(pg.mixer.Sound(buffer=data))
        w,h=win.get_size()
        w=min(w,h*4//3);h=w*3//4
        win.fill(INK)
        win.blit(pg.transform.scale(g.draw(),(w,h)),((win.get_width()-w)//2,(win.get_height()-h)//2))
        pg.display.flip()
if __name__=='__main__':
    args=[a for a in sys.argv[1:] if a!='--test']
    if args:path=Path(args[0]).resolve()
    else:
        folder=Path(sys.executable).parent if getattr(sys,'frozen',False) else ROOT
        path=next((p for p in folder.iterdir() if p.suffix.lower()=='.iso'),None)
        if not path:path=next(folder.glob('Hot-Wheels*.zip'),None)
        if not path:raise SystemExit('Pass your English disc ISO or ZIP as the first argument.')
    with tempfile.TemporaryDirectory() as tmp:
        if path.suffix.lower()=='.zip':
            with zipfile.ZipFile(path) as z:
                entry=z.getinfo('Hot Wheels - Stunt Track Driver.iso')
                path=Path(tmp)/'game.iso'
                with z.open(entry) as src,path.open('wb') as dst:shutil.copyfileobj(src,dst)
        native(path,'--test' in sys.argv)
