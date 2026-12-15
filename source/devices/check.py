"""Cross-check device state and transitions against the original with scripted COM reads."""
import ctypes as C
import hashlib, random, struct, subprocess, sys, tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as AX, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP
from unicorn.x86_const import UC_X86_REG_EDX as DX, UC_X86_REG_EBX as BX, UC_X86_REG_ECX as CX

if not __debug__: raise SystemExit("Assertions must be enabled")
root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(dir=root) as d:
    so=d+'/devices.so'
    subprocess.run(['cc','-std=c11','-fPIC','-shared','-Wall','-Wextra','-Werror','-pedantic','-O2',
                    str(root/'devices.c'),'-o',so],check=True)
    lib=C.CDLL(so)
exe=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,exe[1024:1024+177152])
u.mem_write(0x440000,exe[0x2b800:0x75400])
def put(a,v): u.mem_write(a,struct.pack('<I',v&0xffffffff))
def get(a): return struct.unpack('<I',u.mem_read(a,4))[0]
def run(addr,a=0,d=0,b=0,c=0):
    for reg,v in [(SP,0x710000),(AX,a),(DX,d),(BX,b),(CX,c)]: u.reg_write(reg,v)
    u.emu_start(addr,0x780000,count=30000)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004
    return u.reg_read(AX)
put(0x710000,0x780000)
for i in range(3):
    put(0x5fbf60+4*i,0x720000+16*i)
    put(0x720000+16*i,0x721000)
put(0x5fbf6c,1)
put(0x5fbf70,0)
def stub(slot,n,fn):
    addr=0x730000+4*len(stubs)
    stubs.append(addr)
    put(slot,addr)
    u.mem_write(addr,struct.pack('<BH',194,n))
    def hook(cpu,pc,size,data):
        sp=cpu.reg_read(SP)
        result=fn(*(get(sp+offset) for offset in range(4,n+1,4)))
        if result is not None: cpu.reg_write(AX,result&0xffffffff)
    u.hook_add(UC_HOOK_CODE,hook,begin=addr,end=addr)
stubs=[]
def tick():
    global clock
    clock+=1
    return clock
def com_read(obj,size,buf,count,flags):
    i=(obj-0x720000)//16
    assert size==16 and get(count)==32 and not flags
    put(count,len(events[i])//16)
    if events[i]: u.mem_write(buf,events[i])
    return status[i]
def com_sample(obj,size,buf):
    assert size==80
    u.mem_write(buf,pad)
    return status[2]
stub(0x6a0108,0,tick)
stub(0x6a0110,8,lambda handle,timeout:1-ready[handle])
stub(0x721028,20,com_read)
stub(0x72101c,4,lambda obj:acquire_device((obj-0x720000)//16))
stub(0x721064,4,lambda obj:poll)
stub(0x721024,12,com_sample)
stub(0x722000,0,lambda:trace.append(u.reg_read(AX)))
I,U,P=C.c_int32,C.c_uint32,C.c_void_p
class State(C.Structure):
    _fields_=[('keys',U*885),('axes',I*10),('queue',U*38),('timing',U*2),
              ('capture',P*3),('recorded',U*5),('play',P*3),('due',U),('handlers',P*295)]
s=State()
ref=C.byref(s)
def read(i,p,n):
    C.memmove(p,events[i],len(events[i]))
    n[0]=len(events[i])//16
    return status[i]
def sample(p):
    C.memmove(p,pad,len(pad))
    return status[2]
clock_fn=C.CFUNCTYPE(U)(tick)
functions=[clock_fn,C.CFUNCTYPE(I,I)(lambda i:ready[i]),C.CFUNCTYPE(I,I,P,C.POINTER(U))(read),
           C.CFUNCTYPE(I,I)(lambda i:acquire_device(i)),C.CFUNCTYPE(I)(lambda:poll),C.CFUNCTYPE(I,P)(sample)]
host=(P*6)(*(C.cast(fn,P) for fn in functions))
notify=C.CFUNCTYPE(None,U)(lambda i:trace.append(i))
slot=C.pointer(notify)
for k in range(295):
    run(0x428ccc,k,0x722000)
    lib.bind_key(ref,k,slot)
rng=random.Random(1789)
r=rng.randrange
def compare(address,buf):
    expected=u.mem_read(address,len(buf))
    if expected!=buf:
        i=next(i for i,b in enumerate(buf) if b!=expected[i])&~3
        raise AssertionError((trial,hex(address+i),get(address+i),int.from_bytes(buf[i:i+4],'little')))
base=0x740000
record=C.create_string_buffer(48*16)
lost=I(0x8007001e).value
def acquire_device(i):return acquire
clock=0
for trial in range(1024):
    clock+=r(1000)
    if trial%32==0:
        active=r(2)
        run(0x428c7c,active)
        lib.buffer_keys(ref,active)
        run(0x428c98,700,100)
        lib.repeat_timing(ref,700,100)
        run(0x428da0,base,48,1,1)
        clock-=1
        lib.start_recording(ref,record,48,1,1,clock_fn)
    for _ in range(r(5)):
        assert run(0x428ca4)==lib.pop_key(ref)
    enabled=r(2)
    run(0x428d84,enabled)
    lib.pad_enable(ref,enabled,1)
    run(0x428d7c,32)
    lib.pad_buttons(ref,32)
    s.axes[6:]=[-1,1,-2,2]
    u.mem_write(0x5fc428,bytes(s.axes)[24:])
    ready=[r(2),r(2)]
    status=[rng.choice([0]*15+[1,lost,-1]) for _ in range(3)]
    poll=rng.choice([0]*9+[-1])
    acquire=-r(2)
    pad=struct.pack('<ii40x32B',r(-3,4),r(-3,4),*(r(2)*128 for _ in range(32)))
    events=[b''.join(struct.pack('<IIII',r(1,256),r(256),0,0) for _ in range(r(33))),
            b''.join(struct.pack('<IiII',rng.choice([0,4,8,12,13,14,15]),r(-256,256),0,0) for _ in range(r(33)))]
    trace=[]
    before=clock
    result=run(0x4284bc)
    after,expected=clock,trace
    clock,trace=before,[]
    assert lib.poll_devices(ref,host)==result,trial
    assert trace==expected,(trial,trace,expected)
    assert clock==after,(trial,clock,after)
    for addr,field in [(0x5fb16c,s.keys),(0x5fc410,s.axes),(0x5fc67c,s.queue)]:
        compare(addr,bytes(field))
    compare(0x5fc720,bytes(s.recorded)[:4])
    compare(0x5fc734,bytes(s.recorded)[4:])
    compare(base,bytes(record))
    if trial%32==31:
        run(0x428dec,0x750000)
        count=lib.stop_recording(ref)
        assert get(0x750000)==count
        run(0x428e2c,base,count)
        clock-=1
        lib.start_playback(ref,record,count,clock_fn)
        for step in [100,1000,3000,50000 if trial%64==31 else 0]:
            clock+=step
            before=clock
            run(0x4293ac)
            after,clock=clock,before
            lib.poll_playback(ref,clock_fn)
            assert after==clock and s.due==get(0x5fc730)
            compare(0x5fc410,bytes(s.axes))
        run(0x428e5c,0x750000)
        assert get(0x750000)==lib.stop_playback(ref)
print("Matched 1024 scripted device polls and 32 recording/playback sessions.")

# Acquisition failure paths distinguish the optional pad from mouse and keyboard.
def acquire_device(i):
    trace.append(('acquire',i))
    return -int(failed==i)
actions=['unacquire','release','close']
def action(label):
    return lambda obj:trace.append((label,obj))
for addr,label in zip([0x721020,0x721008,0x6a00f8],actions):
    stub(addr,4,action(label))
hooks=[C.CFUNCTYPE(None,C.c_size_t)(action(label)) for label in actions]
handles=[0x5fbf60,0x5fbf64,0x5fbf68,0x5fbf44,0x5fbf5c,0x5fbf6c,0x5fbf70]
for failed in [-1,0,1,2]:
    for present in [0,1]:
        objects=[0x720000+16*i for i in range(5)]+[55,66]
        if not present: objects[2]=0
        for addr,value in zip(handles,objects):
            put(addr,value)
            if value>66: put(value,0x721000)
        h=(P*10)(*objects,*(C.cast(fn,P) for fn in hooks))
        u.mem_write(0x5fb16c,b'\1'*2360)
        C.memset(ref,1,2360)
        trace=[]
        result=run(0x42835c)
        run(0x4283d8)
        expected,trace=trace,[]
        assert result==lib.acquire_devices(ref,host,h)
        lib.release_devices(ref,h)
        assert expected==trace and not any(h[:7]) and not any(map(get,handles))
        compare(0x5fb16c,bytes(s.keys))
        compare(0x5fc410,bytes(s.axes))
def show(up):
    global counter
    counter+=1 if up else -1
    trace.append(up)
    return counter
stub(0x6a019c,4,show)
for visible in [0,1]:
    for initial in range(-8,9):
        counter,trace=initial,[]
        run(0x428d00 if visible else 0x428d34)
        expected,counter,trace=trace,initial,[]
        lib.cursor_visible(visible,C.CFUNCTYPE(I,I)(show))
        assert counter==visible-1 and trace==expected
x,y=I(),I()
run(0x428d68,0x750000,0x750004)
lib.pad_position(ref,C.byref(x),C.byref(y))
compare(0x750000,struct.pack('<ii',x.value,y.value))
data=bytes(range(20))
u.mem_write(0x750000,data)
guid=C.create_string_buffer(16)
for dest in [0,0x750100]:
    put(0x710004,0x750000)
    put(0x710008,dest)
    u.reg_write(SP,0x710000)
    u.emu_start(0x428eb4,0x780000,count=30)
    assert u.reg_read(SP)==0x71000c
    assert u.reg_read(AX)==lib.first_device_guid(data,guid if dest else None)==0
    if dest: compare(dest,bytes(guid))
print("Matched 8 acquisition/release paths, 34 cursor cases, position and GUID helpers.")

from unicorn.x86_const import UC_X86_REG_FPCW
u.reg_write(UC_X86_REG_FPCW,0x37f)
def prop(kind,data):
    trace.append((kind,data))
    return -int(len(trace)==fail_at)
stub(0x721018,12,lambda obj,k,p:prop(k,bytes(u.mem_read(p,get(p)))))
setter=C.CFUNCTYPE(I,U,P)(lambda k,p:prop(k,C.string_at(p,U.from_address(p).value)))
for trial in range(256):
    present=trial%9!=0
    fail_at=r(8) if trial%2 else 0
    put(0x5fbf68,0x720020 if present else 0)
    axes=b''.join(struct.pack('<ii3d',r(-500,0),r(1,500),rng.random(),rng.random(),rng.random()) for _ in range(2))
    if trial in (2,4,6):
        scale={2:1e80,4:float('nan'),6:float('inf')}[trial]
        axes=struct.pack('<ii3d',-1000,1000,scale,-scale,scale)*2
    buttons=r(33)
    u.mem_write(0x710004,axes[8:]+struct.pack('<I',buttons))
    u.reg_write(SP,0x710000)
    u.reg_write(AX,int.from_bytes(axes[:4],'little'))
    u.reg_write(DX,int.from_bytes(axes[4:8],'little'))
    trace=[]
    u.emu_start(0x427b94,0x780000,count=3000)
    assert u.reg_read(SP)==0x710040
    expected,trace=trace,[]
    result=lib.calibrate_pad(ref,present,axes,buttons,setter)
    assert result==u.reg_read(AX) and expected==trace,(trial,expected,trace)
    compare(0x5fc410,bytes(s.axes))
print("Matched 256 joystick calibration traces.")
