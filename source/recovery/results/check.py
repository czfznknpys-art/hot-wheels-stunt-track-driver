"""Compare observable sprite, timer, phase, audio and particle behavior against STUNT.EXE."""
import ctypes as C
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EDX, UC_X86_REG_EBX,
                               UC_X86_REG_ECX, UC_X86_REG_ESP)

if not __debug__:
    raise SystemExit("Run with assertions enabled")
root = Path(__file__).resolve().parent
pe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(pe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86, UC_MODE_32)
from unicorn.x86_const import UC_X86_REG_FPCW
u.reg_write(UC_X86_REG_FPCW,0x37f)
u.mem_map(0x400000, 0x400000)
u.mem_write(0x410000, pe[1024:1024+177152])
u.mem_write(0x440000, pe[0x2b800:0x75400])
with tempfile.TemporaryDirectory() as tmp:
    so = tmp + '/results.so'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
                    '-O2', '-shared', '-fPIC', str(root/'results.c'), '-o', so], check=True)
    lib = C.CDLL(so)

def put(addr, *values):
    u.mem_write(addr, struct.pack('<'+'I'*len(values), *(v & 0xffffffff for v in values)))

def read(addr):
    return struct.unpack('<I', u.mem_read(addr, 4))[0]

I, U = C.c_int32, C.c_uint32
service = C.CFUNCTYPE(U, I, I, I, U)
fields = dict(zip(
    '''gold silver bronze width height x y small_width seconds show mode first played
    awards score award_x award_y trick_x trick_y crash_x crash_y frame frames
    deadline flags counted flag2 fire flag3 page_start active sound enabled expired
    particles pressed armed left right middle reveal reveal_flags score_x score_y partial_x partial_y crashes backdrop next_spawn sample spawn_flags burst_size fps'''.split(),
    [0x5f9f58,0x5f9f60,0x5f9f68,0x4854c4,0x4854c8,0x4854cc,0x4854d0,0x48548c,
     0x5d3d54,0x5d3d58,0x486844,0x5f9ca0,0x5f9c2c,0x5d3d48,0x5d3d50,
     0x4854fc,0x485500,0x485598,0x48559c,0x4855cc,0x4855d0,0x4855a0,0x485594,
     0x5f97a0,0x5f97a4,0x5f97a8,0x5f97ac,0x5f97b8,0x5f97bc,0x486838,
     0x5f9bf8,0x5f9be0,0x5f9c20,0x5f9c24,0x5f9cd0,0x5fb6ec,0x5fb250,
     0x5fb56c,0x5fb570,0x5fb574,0x5f97b0,0x5f97b4,0x48560c,0x485610,0x485564,0x485568,0x5d3d4c,0x48680c,0x5f97c0,0x5f97c4,0x5f97c8,0x5f9be4,0x485428], strict=True))
class State(C.Structure):
    _fields_ = [(k,U) for k in fields] + [('banks',C.POINTER(U)*6),('call',service)]

@service
def event(op, x, y, arg):
    global now, busy
    trace.append((op,x,y,arg))
    if op == 13:
        return (trace.count((13,0,0,0))*13437)%32768
    if op == 17:
        return hit & 0xffffffff
    if op == 15:
        return base
    if op == 1:
        now += 50
        return now
    if op == 3:
        return 45
    if op == 4:
        busy -= 1
        return int(busy > 0)
    return 0

A,D,B,H = UC_X86_REG_EAX,UC_X86_REG_EDX,UC_X86_REG_EBX,UC_X86_REG_ECX
screen = 0x640000
def hook(cpu, address, size, op):
    if not op:
        x,y,mask,sprite,dst = struct.unpack('<iiIII',cpu.mem_read(cpu.reg_read(UC_X86_REG_ESP)+4,20))
        assert mask == 15 and dst == screen
        event(0,x,y,sprite)
    else:
        arg = cpu.reg_read(A) if op in (3,4,18) else 0
        if op == 14:
            arg = cpu.reg_read(D)
        result = event(op,cpu.reg_read(D) if op==3 else 0,
                       read(cpu.reg_read(UC_X86_REG_ESP)+8) if op==3 else 0,arg)
        if op in (1,3,4,13,15,17):
            cpu.reg_write(A,result)

saved={}
for op, addr in enumerate([0x410544,0x770000,0x414e88,0x417b68,0x41757c,0x413ac0,
                           0x42271c,0x4239cc,0x42dd80,0x423048,0x42327c]):
    original=bytes(u.mem_read(addr,3))
    u.mem_write(addr,b'\xc2\x08\x00' if op==3 else b'\xc3')
    saved[addr]=original,u.hook_add(UC_HOOK_CODE,hook,op,addr,addr)
put(0x6a0108,0x770000)
put(0x5f9c8c,0)
put(0x48542c,1)
banks = [(U*64)(*range(k,k+64)) for k in range(100,700,100)]
base = 0x600000
for i,addr in enumerate([0x4854bc,0x485484,0x4854f4,0x485590,0x4855c4,0x48555c]):
    put(addr,base+256*i)
    u.mem_write(base+256*i,bytes(banks[i]))
class Control(C.Structure):
    _fields_ = [('x',I),('y',I),('frame',I),('sprites',C.POINTER(U))]
controls = (Control*3)(*(Control(140+i,85-i,4-i,banks[i]) for i in range(3)))
put(0x486824,0x611000)
put(0x48682c,3)
for i, obj in enumerate(controls):
    put(0x611020+i*88,base+256*i,0,obj.x,obj.y,0,0,0,obj.frame)
wheels = (I*15)(13,17,1,3,0,28,30,0,8,0,154,101,1,2,0)
u.mem_write(0x612000,bytes(wheels))
put(0x48572c,0x612000,3)
put(0x485724,base)
put(0x5f9f1c,base)
put(0x5f9f2c,0x613000)
names = {}
cases = 0
def compare(addr,name,args=(),regs=None,start=1000,**options):
    global now, busy, trace, cases
    s = State(gold=59,silver=60,bronze=599,width=13,height=21,x=30,y=23,small_width=9,
              seconds=109,show=1,first=1,awards=6,score=60,award_x=17,award_y=29,
              trick_x=41,trick_y=51,crash_x=43,crash_y=53,frame=3,frames=4,
              sound=1,enabled=1,particles=6,call=event)
    for key,v in options.items():
        assert key in fields
        setattr(s,key,v)
    for i,bank in enumerate(banks):
        s.banks[i]=bank
    for key,p in fields.items():
        put(p,getattr(s,key))
    put(0x5b44a0,screen)
    if addr == 0x423814:
        image = (C.c_ubyte*(640*480))()
        particles = (C.c_ubyte*240)(*range(240))
        u.mem_write(screen,bytes(image))
        u.mem_write(0x613000,bytes(particles))
        regs=args
        args=(*args,image,particles)
    if addr in (0x423048,0x423660,0x42327c):
        image=(C.c_ubyte*307200)()
        particles=(C.c_ubyte*4000)()
        for i in range(s.particles):
            struct.pack_into('<ff6Iff',particles,i*40,50.0+i,90.0,9,args[0],500,15,100,2000,1.5,2.5)
        u.mem_write(screen,bytes(image))
        u.mem_write(0x613000,bytes(particles))
        regs=(0,)
        args=(particles,) if addr==0x423048 else (particles,0 if addr==0x423660 else image)
    for r,v in zip((A,D,B,H),args if regs is None else regs):
        u.reg_write(r,v)
    u.reg_write(UC_X86_REG_ESP,0x710000)
    put(0x710000,0x780000)
    now,busy,trace=start,3,[]
    u.emu_start(addr,0x780000,count=50000)
    assert u.reg_read(UC_X86_REG_ESP)==0x710004
    expected=trace
    now,busy,trace=start,3,[]
    fn = getattr(lib,name)
    fn.restype=None
    fn(C.byref(s),*args)
    if trace != expected:
        i=next((n for n,(a,b) in enumerate(zip(trace,expected)) if a!=b),min(len(trace),len(expected)))
        raise AssertionError((name,options,i,trace[i:i+4],expected[i:i+4]))
    for key,p in fields.items():
        assert getattr(s,key)==read(p),(name,key,getattr(s,key),read(p))
    if addr in (0x423814,0x423048,0x423660,0x42327c):
        assert bytes(image)==u.mem_read(screen,len(image))
        assert bytes(particles)==u.mem_read(0x613000,len(particles)),(name,options,[(i,a,b) for i,(a,b) in enumerate(zip(bytes(particles),u.mem_read(0x613000,len(particles)))) if a!=b][:10])
    names[addr]=name
    cases+=1

compare(0x4217d0,'result_panels',(banks[0],),(screen,))
compare(0x421098,'result_wheels',(wheels,3,banks[0]),())
compare(0x421844,'result_controls',(controls,3),())
compare(0x421f30,'result_records')
compare(0x4240e0,'result_sprite',(40,70,2,banks[0]),(40,70,2,base))
for i in (0,1,9):
    compare(0x423e4c,'result_minutes',(50,80,i,11))
    compare(0x424024,'small_minutes',(30,87,i))
    compare(0x423ea4,'result_seconds',(95,80,i+50,22))
    compare(0x424074,'small_seconds',(95,87,i+40))
    compare(0x4238b8,'trick_icon',(i,3))
for count in (0,5,6,17,99,100,308):
    compare(0x423f20,'result_count',(107,62,count))
    compare(0x4238fc,'crash_icons',(count,))
    compare(0x4224c8,'result_awards',awards=count)
for flags,deadline in [(0,0),(1,1049),(1,1050),(3,1051)]:
    for n in (-1,0,1,4,7):
        compare(0x422570,'trick_row',score=n*10,flags=flags,deadline=deadline)
        compare(0x422648,'trick_count',(n,),flag2=flags,counted=deadline)
for mode in range(-1,5):
    for seconds in (0,59,599,600):
        for active in (0,1):
            compare(0x422278,'result_page',mode=mode,seconds=seconds,active=active,show=active)
for option in ({},{'particles':0},{'pressed':1},{'pressed':1,'armed':1},
               {'left':1},{'right':1},{'middle':1},{'enabled':0},{'flag3':1}):
    for start in (1000,14900,14901,30000):
        compare(0x422ee4,'result_fireworks',start=start,**option)
for x,y in [(0,0),(639,479),(639,480),(640,479),(-1,5),(5,-1)]:
    for index in (0,3,5):
        compare(0x423814,'particle_plot',(index,x,y,199))
def run(addr,a=0,d=0,b=0):
    global cases
    for reg,val in ((A,a),(D,d),(B,b),(UC_X86_REG_ESP,0x710000)):
        u.reg_write(reg,val)
    put(0x710000,0x780000)
    u.emu_start(addr,0x780000,count=5000)
    assert u.reg_read(UC_X86_REG_ESP)==0x710004
    cases+=1
    return I(u.reg_read(A)).value

for current in (-2048,0,2047):
    for target in (-2048,0,2047):
        for limit in (0,1,2048,4096):
            assert lib.result_approach(current,target,limit)==run(0x429460,current,target,limit)
names[0x429460]='result_approach'
for low in (0,1):
    for cropped in (0,1):
        display=(I*4)(low,cropped)
        put(0x5f7478,low,cropped)
        run(0x425854)
        lib.cycle_display(display)
        assert list(display)==[read(p) for p in (0x5f7478,0x5f747c,0x5f9c04,0x5f9c08)]
names[0x425854]='cycle_display'

def clear(cpu,addr,size,data):
    assert (cpu.reg_read(A),cpu.reg_read(D),cpu.reg_read(B))==(screen,0,307200)
    cpu.mem_write(screen,bytes(307200))
clearhook=u.hook_add(UC_HOOK_CODE,clear,None,0x42dd80,0x42dd80)
for valid in (0,1):
    page = (C.c_ubyte*307201).from_buffer_copy(b'\x88'*307201)
    u.mem_write(screen,bytes(page))
    run(0x425bbc,screen if valid else 0)
    lib.clear_page(page if valid else None)
    assert bytes(page)==u.mem_read(screen,len(page))
names[0x425bbc]='clear_page'

@C.CFUNCTYPE(U,I,C.c_char_p,U)
def picture(op,file,image):
    events.append((op,file,image))
    return 0 if file == failed else file[7]+1024

def pcx(cpu,addr,size,op):
    global filename
    args=cpu.reg_read(UC_X86_REG_ESP)+4
    if op==4:
        filename=bytes(cpu.mem_read(read(args+12),12))
    elif op==0:
        put(cpu.reg_read(D),640)
        put(cpu.reg_read(B),480)
        cpu.reg_write(A,picture(0,filename,0))
    elif op==1:
        x,y,w,h,image,dst=struct.unpack('<6I',cpu.mem_read(args,24))
        assert (x,y,w,h,dst)==(0,0,640,480,screen)
        picture(1,filename,image)
    else:
        picture(op,filename,cpu.reg_read(A) if op==2 else 0)

pcx_hooks={}
for op,addr in enumerate([0x411000,0x4103dc,0x42dce7,0x4267d4,0x433a41]):
    u.mem_write(addr,b'\xc3')
    pcx_hooks[addr]=u.hook_add(UC_HOOK_CODE,pcx,op,addr,addr)
for flags in range(8):
    for stage in (5,6):
        for failed in (None,b'congratf.pcx',b'congratg.pcx',b'congratt.pcx'):
            awards=(flags&1,flags&2,flags&4)
            put(0x5f9ca0,*awards)
            put(0x5d3d4c,stage)
            events=[]
            run(0x420758)
            expected,events=events,[]
            assert lib.result_backdrop(picture,*awards,stage)==read(0x48680c)
            assert events==expected,(events,expected)
names[0x420758]='result_backdrop'
def restore(addr):
    data,handle=saved[addr]
    u.hook_del(handle)
    u.mem_write(addr,data)
    u.ctl_remove_cache(addr,addr+4096)
def stub(addr,op):
    u.mem_write(addr,b'\xc3')
    u.hook_add(UC_HOOK_CODE,hook,op,addr,addr)
stub(0x4214a0,11)
stub(0x433ae8,13)
stub(0x4339b4,14)
stub(0x4157e8,15)
restore(0x4239cc)
for mode in (0,2,3):
    for n in (0,1,6):
        compare(0x4239cc,'crash_phase',crashes=n,mode=mode,awards=1)
restore(0x42271c)
for mode in (0,1,2):
    for score in (-1,0,3,10,25,50,1000):
        compare(0x42271c,'trick_phase',score=score,mode=mode,awards=0)
restore(0x423048)
restore(0x42327c)
for start in (0,1000,5000):
    for flags in (0,1):
        compare(0x423048,'rocket_spawn',(1,),spawn_flags=flags,start=start)
    compare(0x423660,'rocket_burst',(1,),burst_size=3,start=start)
    for kind in (1,2,3,4):
        compare(0x42327c,'rocket_update',(kind,),fps=30,particles=2,start=start)
put(0x5f9ef8,base)
for a,b,c in [(0,0,0),(100,100,100),(600,110,400)]:
    put(0x5f73b0,a)
    put(0x5f73c4,b)
    put(0x5f73ac,c)
    compare(0x4205ec,'vehicle_meters',(a,b,c,banks[0]),())
for fill in (0,1):
    for x,y,r,b in [(30,20,38,50),(0,0,0,0),(45,76,50,76)]:
        page=(C.c_ubyte*307200)()
        u.mem_write(screen,bytes(page))
        put(0x710000,0x780000,fill)
        for reg,val in zip((A,D,B,H,UC_X86_REG_ESP),(x,y,r,b,0x710000)):
            u.reg_write(reg,val)
        u.emu_start(0x421dd0,0x780000,count=50000)
        lib.piece_rect(page,x,y,r,b,fill)
        assert bytes(page)==u.mem_read(screen,len(page))
        cases+=1
names[0x421dd0]='piece_rect'
s=State(call=event)
for old in (0,base):
    put(0x5f9f14,old)
    put(0x5f9ce8,9)
    handle,count=U(old),I(9)
    trace=[]
    run(0x4215d8)
    expected,trace=trace,[]
    lib.piece_load(C.byref(s),C.byref(handle),C.byref(count))
    assert handle.value==read(0x5f9f14) and count.value==read(0x5f9ce8) and trace==expected
names[0x4215d8]='piece_load'
u.hook_del(clearhook)
u.hook_del(saved[0x42dd80][1])
def fill_hook(cpu,address,size,data):
    cpu.mem_write(cpu.reg_read(A),bytes([cpu.reg_read(D)&255])*cpu.reg_read(B))
u.hook_add(UC_HOOK_CODE,fill_hook,None,0x42dd80,0x42dd80)
pieces=(I*12)(50,90,1,5,110,41,2,0,88,125,3,1)
for i in range(3):
    put(0x5fa140+16*i,0x620000+64*i,*pieces[4*i:4*i+2])
    put(0x620020+64*i,*pieces[4*i+2:4*i+4])
put(0x5f9ce0,3)
class Editor(C.Structure):
    _fields_=[('ptr',C.c_void_p*4),('count',I),('reverse',I),('pressed',I),('placed',I),('n',I)]
stub(0x421740,16)
stub(0x421cc8,17)
stub(0x42189c,18)
for reverse in (0,1):
    put(0x5f9c58,reverse)
    compare(0x421b40,'piece_draw',(pieces,3,reverse,banks[0]),(screen,))
    for hit in (-1,0,3):
        for pressed in (0,1):
            put(0x5f9c4c,pressed)
            put(0x5f9c54,0)
            editor=Editor()
            editor.ptr[:]=[C.addressof(t) for t in (pieces,banks[0],banks[0],controls)]
            editor.count,editor.reverse,editor.pressed,editor.n=3,reverse,pressed,3
            compare(0x42162c,'piece_editor',(C.byref(editor),),())
            assert editor.placed==read(0x5f9c54)
u.hook_del(pcx_hooks[0x4103dc])
def badge(cpu,address,size,data):
    x,y,w,h,image,dst=struct.unpack('<6I',cpu.mem_read(cpu.reg_read(UC_X86_REG_ESP)+4,24))
    assert (w,h,dst)==(13,19,screen)
    event(19,x,y,image)
u.hook_add(UC_HOOK_CODE,badge,None,0x4103dc,0x4103dc)
badges=(I*15)()
put(0x5f9f0c,base)
for i in range(3):
    badges[i*5:(i+1)*5]=[75+i,40+i,13,19,i]
    put(0x611024+i*88,i,75+i,40+i,13,19)
for idx in (-1,0,1,2):
    put(0x5f9cd8,idx)
    compare(0x420da4,'selection_badges',(badges,3,idx,banks[0]),())
def render(cpu,addr,size,op):
    if op in (22,27):
        event(op,I(cpu.reg_read(D)).value,I(cpu.reg_read(B)).value,0)
    elif op==20:
        event(op,0,0,cpu.reg_read(A))
    elif op in (23,24,25,26):
        event(op,*{23:(0,0,0),24:(640,480,0),25:(0,0,0xffffffff),26:(-256,-256,1)}[op])
    elif op:
        event(op,0,0,0)
for addr,op in [(0x41b8d0,20),(0x42fb48,21),(0x42fac4,22),(0x4269c4,23),
                (0x430c08,0),(0x430c18,0),(0x430c10,0),(0x430f4c,0),
                (0x42df24,24),(0x416034,0),(0x42df1c,25),(0x43379c,26),
                (0x42fb00,27),(0x42fc1c,28),(0x42fc70,0),(0x42fc7c,0),(0x42f6bc,0)]:
    u.mem_write(addr,{21:b'\xc2\x0c\x00',26:b'\xc2\x10\x00'}.get(op,b'\xc3'))
    u.hook_add(UC_HOOK_CODE,render,op,addr,addr)
mask=(C.c_ubyte*640)()
put(0x486808,0x622000)
put(0x48544c,0,0)
choices=(I*60)()
for i in range(12):
    choices[i*5+2]=i!=1
    choices[i*5+4]=50+i
u.mem_write(0x612000,bytes(choices))
for slot in (0,1,2,8,12,13):
    for pitch in (0,65):
        values=(1,0,1,3,53,pitch,4999,30)
        for addr,v in zip((0x485438,0x5f9c84,0x5f9c4c,0x5f9c28,0x48543c,0x48590c,0x5fa12c,0x485428),values):
            put(addr,v)
        state=(I*10)(*values)
        mask[0]=slot
        put(0x622000,slot)
        trace=[]
        run(0x420acc)
        expected,trace=trace,[]
        lib.vehicle_preview(C.byref(s),state,mask,choices)
        assert trace==expected,(trace,expected)
        assert [state[i] for i in (3,4,6)]==[read(a) for a in (0x5f9c28,0x48543c,0x5fa12c)]
names[0x420acc]='vehicle_preview'
print(len(names),'functions,',cases,'x86 comparisons passed')
