"""Check platform callbacks under a scripted Win32 and DirectInput host."""
import ctypes as C
import hashlib, struct, subprocess, sys, tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as AX, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP, UC_X86_REG_FPCW
if not __debug__: raise SystemExit('Enable assertions')
root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    so=d+'/platform.so'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC','-O2',
                    str(root/'platform.c'),str(root/'../devices/devices.c'),'-o',so],check=True)
    lib=C.CDLL(so)
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
u.reg_write(UC_X86_REG_FPCW,0x37f)
def put(a,v):u.mem_write(a,struct.pack('<I',v&0xffffffff))
def get(a):return struct.unpack('<I',u.mem_read(a,4))[0]
def run(addr,*args,skip=0):
    u.reg_write(SP,0x710000-skip)
    put(0x710000,0x780000)
    for i,v in enumerate(args):put(0x710004+i*4,v)
    u.emu_start(addr,0x780000,count=10000)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004+len(args)*4
    return u.reg_read(AX)
hooks=[]
def stub(slot,n,fn):
    addr=0x730000+4*len(hooks)
    if slot<0x500000:addr=slot
    else:put(slot,addr)
    u.mem_write(addr,struct.pack('<BH',194,n*4))
    def hook(cpu,pc,size,data):
        sp=cpu.reg_read(SP)
        result=fn(*(get(sp+4*i+4) for i in range(n)))
        if result is not None:cpu.reg_write(AX,result&0xffffffff)
    hooks.append(hook)
    u.hook_add(UC_HOOK_CODE,hook,begin=addr,end=addr)
U,P,H,I=C.c_uint32,C.c_void_p,C.c_size_t,C.c_int32
def cb(result,args,fn):
    f=C.CFUNCTYPE(result,*args)(fn)
    hooks.append(f)
    return C.cast(f,P)
def note(*args):trace.append(args);return 99
def peek(a,write):
    note('peek')
    if not queue:return 0
    write(a,struct.pack('<7I',0,queue.pop(0),0,0,0,0,0))
    return 1
def react(a):
    note('dispatch',a)
    if a==2:
        p[2]=1
        put(0x4b4454,1)
stub(0x6a0188,5,lambda a,*_:peek(a,u.mem_write))
stub(0x6a01a0,1,lambda a:note('translate',get(a+4)))
stub(0x6a0170,1,lambda a:react(get(a+4)))
stub(0x6a0168,4,lambda *args:note('default',*args))
stub(0x6a0198,4,lambda *args:note('timer',*args[:3]))
def msg(a):return (U*7).from_address(a)
callbacks=[cb(U,[],lambda:123),cb(None,[],lambda:note('wait')),
           cb(I,[P],lambda a:peek(a,lambda a,b:C.memmove(a,b,28))),
           cb(None,[P],lambda a:note('translate',msg(a)[1])),
           cb(None,[P],lambda a:react(msg(a)[1])),
           cb(U,[P],lambda a:note('default',*msg(a)[:4]))]
for addr,n,label in [(0x6a01a8,0,'wait'),(0x42835c,0,'acquire'),(0x6a01a4,1,'update'),
                     (0x6a0194,1,'focus'),(0x6a0178,2,'kill'),(0x6a016c,1,'destroy')]:
    fn=lambda *args,k=label:note(k,*args)
    stub(addr,n,fn)
    if label=='wait':continue
    callbacks.append(cb(None,[U]*n,fn))
    if label=='acquire':callbacks.append(cb(U,[U]*3,lambda *args:note('timer',*args)))
host=(P*12)(*callbacks)
p=(U*1438)()
addresses=[0x5f7bd8,0x4b444c,0x4b4454,0x4b4458,0x480320,0x480324,0x5f724c,0x5f72a0,
           0x5f72a4,0x5f72a8,0x5f7264,0x5b44f4,0x5fbf40]
def reset(i):
    p[:13]=[13,14 if i&1 else 0,(i>>1)&1,(i>>2)&1,(i>>3)&1,1000,(i>>4)&1,1,123,88,0,345,0]
    for a,v in zip(addresses,p):put(a,v)
    u.mem_write(0x5f837c,b'Z'*5120)
    C.memset(C.addressof(p)+632,90,5120)
lib.platform_bind(p,host)
assert lib.platform_ticks()==123
for i in range(32):
    reset(i)
    assert run(0x414270)==lib.game_instance(p)
    assert run(0x414278)==lib.game_window(p)
    for code,w in [(0x1c,1),(0x1c,0),(0x53,0),(0x112,0xf060),(0x112,0xf061),(0x113,3),(2,0)]:
        reset(i)
        m=(U*7)(14,code,w,42)
        trace=[]
        result=run(0x415004,*m[:4])
        expected,trace=trace,[]
        assert result==lib.window_proc(p,host,m)
        assert trace==expected and p[:13]==[get(a) for a in addresses],(i,code,trace,expected)
        assert bytes(p)[632:]==u.mem_read(0x5f837c,5120)
    for addr,fn in [(0x415434,lib.platform_pump),(0x415480,lib.wait_and_pump_messages),
                    (0x415fd8,lib.pump_status),(0x414358,lib.destroy_window),(0x4152a2,lib.start_window_timer)]:
        reset(i)
        trace,queue=[],list(range(i%10))
        result=run(addr,skip=64 if addr==0x4152a2 else 0)
        expected,trace,queue=trace,[],list(range(i%10))
        p[2]=(i>>1)&1
        value=fn() if addr==0x415434 else fn(p,host)
        if addr in [0x415434,0x415fd8]:assert result==value
        assert trace==expected and p[3]==get(0x4b4458),(i,hex(addr),trace,expected)
print('Matched 224 window messages and 160 pump, timer and shutdown cases.')

# Use distinct vtables for the DirectInput root and the devices.
root_obj,base,dev=0x721000,0x721100,0x721200
put(root_obj,0x722000)
for i in range(3):
    put(base+4*i,0x723000)
    put(dev+4*i,0x723000)
info=bytes(i%256 for i in range(580))
u.mem_write(0x740000,info)
native_info=C.create_string_buffer(info)
def request(label,*args):
    global step
    step+=1
    trace.append((label,*args))
    return -int(step==fail)
def out(ptr,val,native,*args):
    hr=request(*args)
    if native:H.from_address(ptr).value=val if not hr else 0
    else:put(ptr,val if not hr else 0)
    return hr
def enumerate_pad(obj,kind,fn,result,flags):
    assert kind==4 and flags==1 and fn==0x427b70
    hr=request('enum',obj)
    if present and not hr:
        put(result,1)
        u.mem_write(0x5fc438,info)
    return hr
def native_enum(obj,result):
    hr=request('enum',obj)
    H.from_address(result).value=C.addressof(native_info) if present and not hr else 0
    return hr
def new_event():
    return 51+step if request('event')==0 else 0
def property_call(obj,kind,ptr):
    if kind==1:return request('buffer',obj,get(ptr+16))
    return request('property',kind,bytes(u.mem_read(ptr,get(ptr))))
def capabilities(obj,ptr):
    put(ptr+4,256)
    return request('caps',obj)
stub(0x43b2fc,4,lambda inst,v,a,z:out(a,root_obj,0,'input',inst,v))
stub(0x72200c,4,lambda obj,g,a,z:out(a,base+4*[0x489794,0x489784,0x5fc43c].index(g),0,'create',obj,g))
stub(0x722010,5,enumerate_pad)
stub(0x723000,3,lambda obj,g,a:out(a,obj+256,0,'query',obj))
stub(0x72300c,2,capabilities)
stub(0x72302c,2,lambda obj,f:request('format',obj,[0x43add0,0x43ae60,0x43b140].index(f)))
stub(0x723034,3,lambda *a:request('coop',*a))
stub(0x6a00fc,4,lambda *a:new_event())
stub(0x723030,2,lambda *a:request('notify',*a))
stub(0x723018,3,property_call)
stub(0x72301c,1,lambda obj:request('acquire',obj))
for addr,label in [(0x723008,'release'),(0x722008,'release'),(0x723020,'unacquire'),(0x6a00f8,'close')]:
    stub(addr,1,lambda obj,k=label:note(k,obj))
setup=(P*12)(
    cb(I,[U,U,P],lambda inst,v,a:out(a,root_obj,1,'input',inst,v)),
    cb(I,[H,I,P,P],lambda obj,i,g,a:out(a,base+4*i,1,'create',obj,[0x489794,0x489784,0x5fc43c][i])),
    cb(I,[H,P],lambda obj,a:out(a,obj+256,1,'query',obj)),
    cb(I,[H,I],lambda *a:request('format',*a)),
    cb(I,[H,U,U],lambda *a:request('coop',*a)),
    cb(H,[],new_event),
    cb(I,[H,H],lambda *a:request('notify',*a)),
    cb(I,[H,U],lambda *a:request('buffer',*a)),
    cb(I,[H],lambda obj:request('acquire',obj)),
    cb(I,[H,P],native_enum),
    cb(I,[H,P],lambda obj,a:(C.memmove(a,struct.pack('<I',256),4),request('caps',obj))[1]),
    cb(I,[U,P],lambda k,a:request('property',k,C.string_at(a,U.from_address(a).value))))
handles=[0x5fbf60,0x5fbf64,0x5fbf68,0x5fbf44,0x5fbf5c,0x5fbf6c,0x5fbf70]
run(0x427b70,0x740000,0x750000)
assert get(0x750000)==1 and u.mem_read(0x5fc438,580)==info
for present in [0,1]:
    for fail in range(31 if present else 19):
        reset(1)
        for addr in handles:put(addr,0)
        u.mem_write(0x5fc410,bytes(40))
        put(0x5fc418,1)
        h=(P*10)(*[0]*7,*(cb(None,[H],lambda obj,k=label:note(k,obj)) for label in ('unacquire','release','close')))
        d=(U*2000)()
        d[887]=1
        trace,step=[],0
        result=run(0x427e1c)
        expected,trace,step=trace,[],0
        c_result=lib.init_dinput(p,d,h,setup)
        # Original releases the same base twice when GetCapabilities fails.
        if present and fail==21:
            at=expected.index(("caps",dev+8))
            assert expected[at-1]==expected[at+1]==("release",base+8)
            del expected[at+1]
        assert c_result==result and trace==expected,(present,fail,expected,trace)
        assert [v or 0 for v in h[:7]]==[get(a) for a in handles]
        assert bytes(d)[3540:3580]==u.mem_read(0x5fc410,40)
        assert p[12]==get(0x5fbf40)
print('Matched 49 DirectInput traces and checked one deliberate duplicate-release correction.')

def string(a):
    return bytes(u.mem_read(a,12)).split(b'\0')[0]
def register(addr):
    style,proc,e1,e2,instance,icon,cursor,brush,menu,name=struct.unpack('<10I',u.mem_read(addr,40))
    assert proc==0x415004 and not(e1 or e2 or menu)
    return note('register',style,instance,icon,cursor,brush,string(name))
def create(ex,name,title,style,x,y,width,height,parent,menu,instance,param):
    assert not(ex or x or y or parent or menu or param)
    return note('create',string(name),string(title),style,width,height,instance)
stub(0x6a0180,2,lambda _,a:note('icon',a))
stub(0x6a017c,2,lambda _,a:note('cursor',a))
stub(0x6a00d0,1,lambda a:note('brush',a))
stub(0x6a018c,1,register)
stub(0x6a0174,1,lambda a:note('metric',a))
stub(0x6a0164,12,create)
S=C.c_char_p
window=(P*7)(*(cb(U,[U],lambda a,k=k:note(k,a)) for k in ['icon','cursor','brush']),
             cb(None,[U]*5+[S],lambda *a:note('register',*a)),cb(U,[U],lambda a:note('metric',a)),
             cb(U,[S,S,U,U,U,U],lambda *a:note('create',*a)),cb(None,[I],lambda a:note('failed',a)))
for mode in [0,1]:
    reset(0)
    put(0x480328,mode)
    trace=[]
    run(0x4150f0)
    expected,trace=trace,[]
    assert lib.create_main_window(p,host,window,mode)==1
    assert trace==expected and p[1]==get(0x4b444c) and p[3]==get(0x4b4458)
print('Matched both window creation modes.')
