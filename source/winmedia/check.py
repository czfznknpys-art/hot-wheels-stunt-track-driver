"""Differential tests for media calls with scripted Win32 and file services."""
import ctypes as C
import hashlib, random, struct, sys, subprocess, tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as AX, UC_X86_REG_EBX as BX,
    UC_X86_REG_ECX as CX, UC_X86_REG_EDX as DX, UC_X86_REG_ESP as SP)

if not __debug__: raise RuntimeError('Run without -O')
pe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(pe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
tmp = tempfile.TemporaryDirectory()
base = Path(tmp.name)
path = base/'data'
so = base/'media.so'
subprocess.run(['cc','-std=c11','-pedantic','-O2','-Wall','-Wextra','-Werror',
                '-shared','-fPIC',Path(__file__).with_name('winmedia.c'),'-o',so],check=True)
lib = C.CDLL(str(so))
u = Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,pe[1024:1024+177152])
u.mem_write(0x440000,pe[0x2b800:0x75400])
def put(a,x): u.mem_write(a,struct.pack('<I',x))
def get(a): return struct.unpack('<I',u.mem_read(a,4))[0]
def string(a): return bytes(u.mem_read(a,512)).split(b'\0')[0]
stack,obj,vt,buf,raw = 0x710000,0x720000,0x721000,0x730000,0x740000
def run(addr,a=0,b=0,c=0,d=0):
    global events,pos,written
    events,pos,written = [],0,bytearray()
    put(stack,0x780000)
    for reg,val in [(SP,stack),(AX,a),(BX,b),(CX,c),(DX,d)]: u.reg_write(reg,val)
    try: u.emu_start(addr,0x780000)
    except Exception:
        from unicorn.x86_const import UC_X86_REG_EIP
        print(hex(u.reg_read(UC_X86_REG_EIP)),events)
        raise
    return u.reg_read(AX)
put(obj,vt)
put(0x494030,obj)
put(0x494074,obj)
put(0x4940d0,16)
put(0x494091,1)
def handle(cpu,addr,size,op):
    global pos
    a,b,d,sp = [u.reg_read(i) for i in (AX,BX,DX,SP)]
    def arg(i): return get(sp+4*i)
    result = 0
    if op=='strlen': result = len(string(a))
    elif op=='open':
        result = buf if exists else 0
    elif op=='close': events.append('close')
    elif op=='free': events.append('free')
    elif op=='read':
        part = data[pos:pos+d]
        if part: u.mem_write(a,part)
        pos += len(part)
        result = int(len(part)==d and d>0)
    elif op=='seek': pos = len(data) if b==2 else d
    elif op=='tell': result = pos
    elif op=='write':
        written.extend(u.mem_read(a,b))
        result = b
    elif op=='putc': written.append(a&255)
    elif op=='key':
        assert arg(1)==0x80000002 and arg(4)==0x20019
        events.append(string(arg(2)))
        put(arg(5),1)
        result = int(fail=='key')
    elif op=='query':
        events.append(string(arg(2)))
        assert get(arg(6))==256
        u.mem_write(arg(5),value+b'\0')
        result = int(fail=='query')
    elif op=='fmt':
        text = string(d)%get(get(b))
        u.mem_write(a,text+b'\0')
    elif op=='msg':
        events.append((string(arg(3)),string(arg(2))))
    else:
        result = int(fail==op)
        if op=='create': put(arg(2),obj)
        if op==6: assert arg(3)==3
        if op==3:
            desc = arg(2)
            assert get(desc)==20
            events.append((3,get(desc+4),get(desc+8),bytes(u.mem_read(get(desc+16),16))))
        else: events.append(op)
        if op==11:
            assert arg(3)==len(data)
            for j,v in enumerate((buf,split,buf+4096,len(data)-split)):
                put(arg(4+j),v)
        if op==19: assert arg(3)==split and arg(5)==len(data)-split
    cpu.reg_write(AX,result)

def hook(addr,op,count=0):
    u.mem_write(addr,struct.pack('<BH',0xc2,count*4))
    u.hook_add(UC_HOOK_CODE,handle,user_data=op,begin=addr,end=addr)
for a,op in [(0x42dc81,'strlen'),(0x42d1c0,'open'),(0x42d4ab,'close'),(0x42d2ac,'read'),(0x42d74c,'seek'),
             (0x42dd98,'tell'),(0x42d9b9,'write'),(0x42db9f,'putc'),(0x42dce7,'free'),
             (0x42dcad,'fmt')]:
    hook(a,op)
for op,n in [(2,1),(3,4),(6,3),(9,2),(11,8),(18,1),(19,5)]:
    addr = 0x761000+16*op
    put(vt+4*op,addr)
    hook(addr,op,n)
for i,(a,op,n) in enumerate([(0x6a01bc,'key',5),(0x6a01c0,'query',6),(0x6a0184,'msg',4)]):
    put(a,0x762000+16*i)
    hook(get(a),op,n)
hook(0x43b308,'create',3)

I,U,P,B,S = C.c_int,C.c_uint,C.c_void_p,C.c_ubyte,C.c_char_p
F = C.CFUNCTYPE
exists = True
rng = random.Random(98)
data = b''
for fail in ('key','query',None):
    for value in [b'',b'C:\\Games\\Stunt',b'Z'*255]:
        for addr,fn in [(0x411550,lib.read_registry_setting),(0x411608,lib.read_cd_directory)]:
            expect = string(run(addr))
            actual = []
            @F(I,S,S,P,C.c_size_t)
            def read(key,name,p,n):
                actual.append(key)
                if fail=='key': return 0
                actual.append(name)
                C.memmove(p,value+b'\0',len(value)+1)
                return int(fail is None)
            out = C.create_string_buffer(256)
            fn(read,out)
            assert events==actual and out.value==expect,(events,actual,expect)
for i in [0,123,99999]:
    u.mem_write(buf,b'Notice\0')
    u.mem_write(raw,b'Error %d\0')
    put(stack+4,buf)
    put(stack+8,raw)
    put(stack+12,i)
    run(0x4116c0)
    actual = []
    show = F(None,S,S)(lambda title,text:actual.append((title,text)))
    lib.media_message(show,b'Notice',b'Error %d',i)
    assert events==actual
print('Registry and dialog comparisons passed')

for width in [1,2,62,63,64,127,640]:
    for pixels in [rng.randbytes(width*3),bytes([255])*width*3,bytes([10])*width*3]:
        palette = rng.randbytes(768)
        u.mem_write(raw,pixels)
        u.mem_write(raw+4096,palette)
        put(buf+20,0)
        put(buf+13,4)
        put(stack+4,3)
        u.mem_write(stack-256,bytes(256))
        assert run(0x4111d8,raw,0,width,raw+4096)==1
        assert lib.save_pcx(pixels,palette,bytes(path),width,3)==1
        assert path.read_bytes()==written,width
exists = False
assert not run(0x4111d8,raw,0,width,raw+4096)
missing = bytes(base/'missing'/'data')
assert not lib.save_pcx(pixels,palette,missing,width,3)
assert not lib.save_pcx(pixels,palette,bytes(path),0,3)
if Path('/dev/full').is_char_device():
    assert not lib.save_pcx(pixels,palette,b'/dev/full',width,3)
assert run(0x412d48)==lib.media_size(missing)==0
exists = True
print('21 PCX writes and missing file checks passed')

crt = C.CDLL(None)
crt.fopen.restype = P
lib.media_word.restype = U
for n in [0,1,2,3,4,8,128,4096]:
    data = rng.randbytes(n)
    path.write_bytes(data)
    assert run(0x412d48)==lib.media_size(bytes(path))
    for length in [0,1,4,8,31]:
        f = P(crt.fopen(bytes(path),b'rb'))
        if length==0:
            assert lib.media_word(f)==run(0x41190c,buf)
        else:
            out = C.create_string_buffer(length)
            assert lib.media_read(f,out,length)==run(0x41193c,buf,length,0,raw)
            assert out.raw[:pos]==u.mem_read(raw,pos)
        crt.fclose(f)
print('40 reads and 8 stream size checks passed')

class Reader(C.Structure):
    _fields_ = [(k,U) for k in ['active','phase','loop','consumed','total','stop_at']]+[
        ('file',P),('cursor',P),('begin',P),('index',I),('predictor',I)]
class Media(C.Structure):
    _fields_ = [('host',P),('reader',Reader),('slot',I),('enabled',I),('allocated',B*17),
                ('format',B*24),('packed',P),('cache',P)]

def event(op):
    actual.append(op)
    return int(fail==op)
def create_buffer(slot,flags,size,fmt):
    actual.append((3,flags,size,C.string_at(fmt,16)))
    return int(fail==3)
def lock(n,p,a,q,b):
    p[0] = C.addressof(first)
    q[0] = C.addressof(second)
    a[0],b[0] = split,n-split
    return event(11)
callbacks = [
    F(I)(lambda:event('create')), F(I,I)(lambda level:event(6)),
    F(I,I)(lambda slot:event(9)), F(None,I)(lambda slot:event(18)),
    F(None,I)(lambda slot:event(2)), F(I,I,U,U,P)(create_buffer),
    F(I,U,C.POINTER(P),C.POINTER(U),C.POINTER(P),C.POINTER(U))(lock),
    F(None,P,U,P,U)(lambda *args:event(19))]
host = (P*8)(*(C.cast(fn,P).value for fn in callbacks))

def init(enabled=1,allocated=1):
    global actual
    actual = []
    m = Media(host=C.addressof(host),slot=16,enabled=enabled)
    put(0x4940d0,16)
    put(0x494074,obj)
    put(0x494091,enabled)
    u.mem_write(0x494080,bytes([allocated])*17)
    m.allocated[:] = [allocated]*17
    put(0x4940a4,1)
    m.reader.active = 1
    return m

def compare(m):
    assert actual==events,(actual,events)
    assert m.slot==get(0x4940d0)
    assert m.enabled==u.mem_read(0x494091,1)[0]
    assert m.reader.active==get(0x4940a4)
    assert bytes(m.allocated)==u.mem_read(0x494080,17)
for enabled in [0,1]:
    for fail in [None,'create',6]:
        m = init(enabled)
        run(0x4118a8)
        lib.init_dsound(C.byref(m))
        compare(m)

valid = b'SLAG'+struct.pack('<I',40)+b'WAVEfmt '+struct.pack('<IHHIIHH',16,1,1,11025,22050,2,16)+b'data'+struct.pack('<I',4)+b'\x00'
for addr,fn in [(0x411ad0,lib.media_file_buffer),(0x411d34,lib.media_default_buffer),
                (0x411e24,lib.media_prepare)]:
    for fail in [None,9,3]:
        for allocated in [0,1]:
            for enabled in [0,1]:
                for data in [valid,b'bad',valid[:28],None]:
                    exists = data is not None
                    if exists: path.write_bytes(data)
                    else: path.unlink(missing_ok=True)
                    m = init(enabled,allocated)
                    u.mem_write(0x4b40d4,bytes(24))
                    run(addr,raw)
                    fn(C.byref(m),bytes(path))
                    events = [ev for ev in events if ev!='close']
                    compare(m)
                    assert bytes(m.format)==u.mem_read(0x4b40d4,24)
for enabled in [0,1]:
    m = init(enabled)
    run(0x411e24)
    lib.media_prepare(C.byref(m),None)
    compare(m)
print('Device initialization and buffer selection passed')

for fail in [11,None]:
    for n in [1,17,1024]:
        data = rng.randbytes(n)
        for split in [0,n//2,n]:
            first = C.create_string_buffer(n)
            second = C.create_string_buffer(n)
            u.mem_write(buf,bytes(8192))
            u.mem_write(raw,data)
            actual = []
            run(0x412524,obj,n,0,raw)
            lib.lock_unlock_audio_buffer(host,data,n)
            assert actual==events
            assert first.raw==u.mem_read(buf,n) and second.raw==u.mem_read(buf+4096,n)

path.write_bytes(valid)
fail = None
crt.malloc.restype = P
for has_file in [0,1]:
    reader = Reader()
    put(0x4940bc,buf if has_file else 0)
    if has_file: reader.file = crt.fopen(bytes(path),b'rb')
    run(0x411710)
    lib.media_close(C.byref(reader))
    assert not reader.file and get(0x4940bc)==0
    assert events==['close']*has_file
    for active in [0,1]:
        m = init()
        m.reader.active = active
        put(0x4940a4,active)
        put(0x4940bc,buf if has_file else 0)
        if has_file: m.reader.file = crt.fopen(bytes(path),b'rb')
        m.packed,m.cache = crt.malloc(32),crt.malloc(32)
        put(0x49409c,buf)
        put(0x4940a0,raw)
        run(0x4117e8)
        lib.media_shutdown(C.byref(m))
        assert not m.packed and not m.cache and not get(0x49409c) and not get(0x4940a0)
        assert bool(m.reader.file)==bool(get(0x4940bc))
        if m.reader.file: crt.fclose(P(m.reader.file))
        assert events[-2:]==['free','free']
        events = [ev for ev in events if ev not in ('close','free')]
        compare(m)
print('Split lock, close and shutdown comparisons passed')
