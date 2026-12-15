"""Isolated menu routines versus the English STUNT.EXE."""
import ctypes as C
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_ESP as SP, UC_X86_REG_EAX as A,
    UC_X86_REG_EBX as B, UC_X86_REG_ECX as CX, UC_X86_REG_EDX as D,
    UC_X86_REG_EIP as IP, UC_X86_REG_FPCW as CW)

if not __debug__:
    raise SystemExit("Enable assertions")
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86, UC_MODE_32)
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, exe[1024:1024+177152])
u.mem_write(0x440000, exe[0x2b800:0x75400])
u.reg_write(CW,0x37f)
U,I,P = C.c_uint32,C.c_int32,C.c_void_p
runtime = C.CDLL(None)
runtime.free.argtypes = [P]
runtime.free.restype = None

def put(a,n):
    u.mem_write(a,struct.pack('<I',n&0xffffffff))

def get(a):
    return struct.unpack('<I',u.mem_read(a,4))[0]

counts = {}
def run(addr,a=0,d=0,b=0,c=0,args=()):
    global reference,actual,sequence
    actual,reference = [],[]
    sequence = iter(samples)
    for i,v in enumerate([0x780000,*args]):
        put(0x710000+4*i,v)
    for k,v in [(SP,0x710000),(A,a),(D,d),(B,b),(CX,c)]:
        u.reg_write(k,v)
    u.emu_start(addr,0x780000,count=100000)
    cleanup = 0 if addr in (0x426778,0x4267d4) else 4*len(args)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004+cleanup
    counts[addr] = counts.get(addr,0)+1
    sequence = iter(samples)
    return u.reg_read(A)

def hook(cpu,addr,size,cmd):
    r = cpu.reg_read
    sp = r(SP)
    a,d,b,c = r(A),r(D),r(B),r(CX)
    stack = lambda i: get(sp+4*i)
    if cmd=='format':
        assert cpu.mem_read(d,10)==b'Error %d!\0'
        formatted = b'Error %d!' % I(get(get(b))).value
        cpu.mem_write(a,formatted+b'\0')
        return
    if cmd=='window':
        cpu.reg_write(A,77)
    elif cmd=='dialog':
        read_text = lambda p: bytes(cpu.mem_read(p,64)).split(b'\0')[0]
        reference.append((cmd,stack(1),read_text(stack(2)),read_text(stack(3)),stack(4)))
        return
    elif cmd=='terminate':
        reference.append((cmd,a))
        return
    elif cmd=='rand':
        cpu.reg_write(A,next(sequence))
    elif cmd=='grow':
        assert a==(0x610000 if n.value else 0) and d==20*(n.value+1)
        cpu.reg_write(A,0x610000)
        return
    elif cmd=='alloc':
        assert a==0x4400
        cpu.reg_write(A,0x680000)
        return
    elif cmd=='sprite':
        assert stack(3)==15 and stack(5)==0x720000
        reference.append((cmd,I(stack(1)).value,I(stack(2)).value,stack(4)))
        return
    elif cmd=='sound':
        assert d==b==c==stack(1)==0
        reference.append((cmd,a,stack(2)))
        return
    elif cmd=='move':
        reference.append((cmd,I(stack(1)).value,I(stack(2)).value))
        return
    elif cmd=='ticks':
        cpu.reg_write(A,12345)
    elif cmd in ('music','track'):
        reference.append((cmd,a))
        return
    elif cmd=='zero':
        assert d==0 and b==768
        cpu.mem_write(a,bytes(b))
        return
    elif cmd in ('palette','size','texture'):
        assert a==42
        cpu.reg_write(A,{'palette':0x670000,'size':64,'texture':0x660000}[cmd])
        return
    elif cmd=='remap':
        assert (a,d,b,c)==(0x660000,64,0x670000,0x671000)
    elif isinstance(cmd,int):
        args = [a,0,0,0]
        if cmd==1:
            args[1:] = struct.unpack('<fff',cpu.mem_read(sp+4,12))
        if cmd==2:
            args[1:3] = [I(d).value,I(b).value]
        if cmd==3:
            assert a==0x720000
            args = [0,d,b,0]
        if cmd==5:
            assert (d,I(b).value,c)==(0,-256,0)
            assert [I(stack(i)).value for i in range(1,5)]==[0,-256,0,1]
            args[2] = -256
        if cmd==6:
            args[1:] = [I(d).value,I(b).value,I(c).value]
        if cmd==7:
            args[1] = d
        if cmd>=8:
            args[0] = 0
        reference.append((cmd,*args))
        return
    reference.append((cmd,))

put(0x6a0184,0x761000)
sites = {'format':0x42dcad,'window':0x414278,'dialog':0x761000,'terminate':0x4338a7,
    'rand':0x433ae8,'grow':0x4339b4,'alloc':0x42d61b,'sprite':0x410544,
    'sound':0x417b68,'move':0x760000,'music':0x41a920,'track':0x41a644,'ticks':0x415fcc,
    'audio':0x41b7ac,'assets':0x427418,'devices':0x4283d8,'zero':0x42dd80,
    'palette':0x430c08,'size':0x430c18,'texture':0x430c10,'remap':0x430f4c}
sites.update(enumerate([0x41b8d0,0x42fb48,0x42fac4,0x42df24,0x42df1c,0x43379c,
                        0x42fb00,0x42fc1c,0x42fc70,0x42fc7c,0x42f6bc]))
for cmd,addr in sites.items():
    pop = {'sound':8,'move':8,'dialog':16,1:12,5:16}.get(cmd,0)
    u.mem_write(addr,b'\xc2'+struct.pack('<H',pop) if pop else b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,cmd,begin=addr,end=addr)

def event(name,*types,result=None,value=None):
    def record(*args):
        actual.append((name,*args))
        return value
    return C.CFUNCTYPE(result,*types)(record)

@C.CFUNCTYPE(I)
def rand():
    actual.append(('rand',))
    return next(sequence)

@C.CFUNCTYPE(None,I,U,I,I,I)
def preview(*args):
    actual.append(args)

def compare():
    assert actual==reference,(actual,reference)

def tests(t):
    global samples,n
    samples = [(t*1337+j*71)%32768 for j in range(512)]
    audio = (U*4)(1+t%6,0,0,t%2)
    put(0x485448,audio[0])
    put(0x5f725c,audio[3])
    run(0x426098)
    lib.start_victory_audio(audio,event('music',U),event('ticks',result=U,value=12345))
    compare()
    assert audio[2]==get(0x5f74cc)
    run(0x4260b0)
    lib.restore_menu_audio(audio,event('track',U),event('audio'))
    compare()
    assert audio[1]==get(0x5f9c80) and audio[2]==get(0x5f74cc)
    run(0x42676c)
    lib.release_menu_devices(event('assets'),event('devices'))
    compare()

    callbacks = [event('window',result=C.c_size_t,value=77),
                 event('dialog',C.c_size_t,C.c_char_p,C.c_char_p,U),event('terminate',I)]
    dialog = (P*3)(*[C.cast(cb,P) for cb in callbacks])
    u.mem_write(0x651000,b'Error %d!\0')
    u.mem_write(0x652000,b'Notice\0')
    for addr,fn in ((0x426778,lib.menu_message),(0x4267d4,lib.menu_fatal)):
        run(addr,args=(0x652000,0x651000,t-20))
        fn(dialog,b'Notice',b'Error %d!',t-20)
        compare()

    n = I(0)
    array = P()
    put(0x5f9f28,0)
    put(0x5f9c7c,0)
    for j in range(3):
        run(0x426534)
        assert lib.spawn_particle(C.byref(array),C.byref(n),rand)
        compare()
        assert get(0x5f9c7c)==n.value
        assert C.string_at(array,n.value*20)==u.mem_read(0x610000,n.value*20)
    rows = (I*15).from_address(array.value)
    for j in range(3):
        rows[j*5+4] = (t+j)%24
    u.mem_write(0x610000,bytes(rows))
    run(0x426620)
    lib.move_particles(array,n)
    assert bytes(rows)==u.mem_read(0x610000,60)
    run(0x4266b0)
    lib.draw_particles(array,n,frames,rand,event('sprite',I,I,U),event('sound',I,I))
    compare()
    assert bytes(rows)==u.mem_read(0x610000,60)
    runtime.free(array)

    targets = (I*24)()
    for i in range(6):
        x,y,w,h = i*10-5,t,9+t,11+i
        ptr = 0x640000+88*i
        for off,val in zip((32,40,44,84),(0x641000+4*i,x,y,t%2)):
            put(ptr+off,val)
        put(0x641000+4*i,0x642000+32*i)
        put(0x64200c+32*i,w)
        put(0x642010+32*i,h)
        targets[4*i:4*i+4] = [x,y,w+h*256,t%2]
    cursor = I(t%6)
    put(0x5f9c18,cursor.value)
    run(0x426838)
    lib.cursor_forward(C.byref(cursor),4,targets,event('move',I,I))
    compare()
    assert get(0x5f9c18)==cursor.value
    cursor.value = t%6
    put(0x5f9c18,cursor.value)
    run(0x4268d0)
    lib.cursor_back(C.byref(cursor),targets,event('move',I,I))
    compare()
    assert get(0x5f9c18)==cursor.value

    for addr in (0x426b00,0x426b64):
        dest = P()
        result = run(addr)
        if addr==0x426b00:
            lib.load_menu_font(C.byref(dest),font)
            result = get(0x5f9f18)
        else:
            dest.value = lib.create_menu_font(font)
        for j in range(256):
            pointer = P.from_address(dest.value+C.sizeof(P)*j).value
            assert C.string_at(pointer,64)==u.mem_read(get(result+4*j),64)
        runtime.free(dest)
    x = [-4,0,50,620,636,641][t%6]
    y = [-3,0,100,476,481][t%5]
    screen = C.create_string_buffer(672*480)
    u.mem_write(0x720000,bytes(screen))
    text = bytes([65,66,t+80,255,0])
    u.mem_write(0x650000,text)
    run(0x426bc4,x,y,0x650000,42,(0x720000,))
    lib.draw_menu_text(font,x,y,text,42,screen)
    assert bytes(screen)==u.mem_read(0x720000,len(screen)),t
    run(0x426c24,x,y,t*3,80,(0x720000,672))
    lib.draw_menu_glyph(font,x,y,t*3,80,screen,672)
    assert bytes(screen)==u.mem_read(0x720000,len(screen)),t

    state = (I*13)(1,0,0,42,18,-35,60,110,0 if t%4==0 else 56,4900+t*3,30+t,88,51)
    if t in (1,2,3,5):
        state[9],state[10] = {1:(100,0),2:(2147483647,1),3:(-2147483648,-1),5:(-40,37)}[t]
    fields = [0x5fa13c,0x485908,0x485900,0x480f34,0x480f40,0x485910,0x485914,0x485918,
              0x48590c,0x5fa12c,0x485428,0x5fa130,0x5fa134]
    for key,value in zip(fields,state):
        put(key,value)
    run(0x426a90,t)
    lib.load_preview(state,t,preview)
    compare()
    run(0x4262a8)
    lib.draw_preview(state,preview)
    compare()
    assert list(state)==[I(get(a)).value for a in fields]
    palette = C.create_string_buffer(768)
    colors = bytes((j+t)%256 for j in range(768))
    u.mem_write(0x670000,colors)
    u.mem_write(0x671000,bytes(palette))
    run(0x4269c4)
    lib.copy_preview_colors(palette,colors)
    assert bytes(palette)==u.mem_read(0x671000,768)
    for i in range(2):
        run(0x426958)
        lib.bind_preview(state,palette,colors,event('remap'),preview)
        compare()
        assert state[0]==get(0x5fa13c)

put(0x6a0190,0x760000)
put(0x5b44a0,0x720000)
put(0x5f9c8c,0)
put(0x486824,0x640000)
put(0x48682c,4)
put(0x486830,0x671000)
put(0x5f9ef4,0x630000)
frames = (U*24)(*range(200,224))
u.mem_write(0x630000,bytes(frames))
font = bytes(u.mem_read(0x481120,16384))
with tempfile.TemporaryDirectory() as tmp:
    so = Path(tmp)/'menusfx.so'
    subprocess.run(['cc','-std=c11','-pedantic','-Wall','-Wextra','-Werror','-O2','-fPIC','-shared',
                    str(Path(__file__).with_name('menusfx.c')), '-o', str(so)],check=True)
    lib = C.CDLL(str(so))
    lib.create_menu_font.restype = P
    for name in ('menu_message','menu_fatal','load_menu_font','draw_menu_text','draw_menu_glyph','load_preview',
                 'draw_preview','bind_preview','copy_preview_colors','cursor_back',
                 'cursor_forward','draw_particles','move_particles','restore_menu_audio',
                 'start_victory_audio','release_menu_devices'):
        getattr(lib,name).restype = None
    for trial in range(72):
        tests(trial)
print(f'{sum(counts.values())} comparisons across {len(counts)} menu routines passed')
