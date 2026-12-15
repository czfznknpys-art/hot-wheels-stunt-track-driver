"""Compare recovered media support routines with the original Watcom executable."""
import ctypes as C
import hashlib, random, struct, sys, subprocess, tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as AX, UC_X86_REG_EBX as BX,
    UC_X86_REG_ECX as CX, UC_X86_REG_EDX as DX, UC_X86_REG_ESP as SP)
if not __debug__: raise RuntimeError('Assertions required')
root = Path(__file__).resolve().parent
tmp = tempfile.TemporaryDirectory()
so = Path(tmp.name)/'support.so'
subprocess.run(['cc','-O2','-Wall','-Wextra','-Werror','-pedantic','-std=c11','-shared','-fPIC',
                root/'support.c',root/'runtime.c',root/'../../assets/assets.c','-lm','-o',so],check=True)
lib = C.CDLL(str(so))
pe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(pe).hexdigest()=='a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
u = Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_map(0,65536)
u.mem_write(0x410000,pe[1024:1024+177152])
u.mem_write(0x440000,pe[0x2b800:0x75400])
def put(a,x): u.mem_write(a,struct.pack('<I',x&0xffffffff))
def get(a): return struct.unpack('<I',u.mem_read(a,4))[0]
stack,obj,buf,raw,dst = 0xf000,0x720000,0x730000,0x740000,0x750000
def run(addr,a=0,d=0,b=0,c=0,arg=0):
    put(stack,0x780000)
    put(stack+4,arg)
    for reg,val in [(SP,stack),(AX,a),(BX,b),(CX,c),(DX,d)]: u.reg_write(reg,val)
    u.emu_start(addr,0x780000)
    return C.c_int(u.reg_read(AX)).value

rng = random.Random(1198)
for i in range(16):
    assert run(0x42d4ff,i)==lib.digit_hex(i)
for i in range(64):
    process = rng.randrange(65536)
    u.mem_write(0x4342ab,b'\xb8'+struct.pack('<I',process)+b'\xc3')
    u.ctl_remove_cache(0x4342ab,0x4342b1)
    run(0x42d50b,raw,i)
    out = C.create_string_buffer(13)
    lib.temp_name(out,process,i)
    assert out.raw==u.mem_read(raw,13)
print('hexadecimal and temporary names passed')

P,I,U = C.c_void_p,C.c_int,C.c_uint
class Format(C.Structure):
    _fields_ = [('cursor',P),('count',I)]
out = C.create_string_buffer(256)
fmt = Format(C.addressof(out),0)
put(obj,buf)
put(obj+16,0)
for c in range(256):
    run(0x42dc9a,obj,c)
    lib.format_char(C.byref(fmt),c)
    assert out.raw[:c+1]==u.mem_read(buf,c+1) and fmt.count==get(obj+16)
print('format cursor passed')
for i in range(512):
    r,g,b = (rng.randrange(256) for _ in range(3))
    if i<64: r,g,b=i//16,i//4%4,i%4
    for fallback in [0,1+i%13]:
        assert lib.color_group(r,g,b,fallback)==run(0x4321cc,r,g,b,fallback)
    rgb = (U*3)(r,g,b)
    lib.brighten(rgb,i%64)
    a = run(0x432bd4,r,g,b,i%64)
    assert list(rgb)==[a,u.reg_read(DX),u.reg_read(BX)]
    palette = rng.randbytes(768) if i%5 else bytes([255,0,255])*256
    u.mem_write(dst,palette)
    got = lib.color_nearest(r,g,b,palette)
    expected = run(0x4322ac,r,g,b,dst)&255
    assert got==expected,(i,got,expected)
    got = lib.shade_nearest(r,g,b,palette,i%2)
    expected = run(0x432480,r,g,b,dst,i%2)
    assert got==expected,(i,got,expected)
for length in [0,1,16,128,255,256,257,4096]:
    source = bytes(rng.randrange(64) for _ in range(768))
    u.mem_write(buf,source)
    for addr,fn in [(0x430f4c,lib.remap_texture),(0x431080,lib.remap_texture_fast)]:
        p = C.create_string_buffer(rng.randbytes(length))
        u.mem_write(raw,p.raw)
        run(addr,raw,length,buf,dst)
        fn(p,length,source,palette)
        assert p.raw==u.mem_read(raw,length+1),(hex(addr),length)
print('Palette and texture comparisons passed')

class View(C.Structure):
    _fields_ = [('base',P),('end',P),('width',I),('height',I),('owned',I),('mode',U)]
class Pages(C.Structure):
    _fields_ = [('used',U),('size',U),('data',P)]
u.mem_write(0x42d61b,b'\xb8'+struct.pack('<I',dst)+b'\xc3')
u.mem_write(0x42dce7,b'\xc3')
view = View()
pages = Pages()
for n in range(1,17):
    run(0x42df1c,n)
    lib.render_mode(C.byref(view),n)
    assert view.mode==get(0x487ef4)
    run(0x42df24,raw,n,n+3)
    lib.render_attach(C.byref(view),P(raw),n,n+3)
    assert (view.base,view.end,view.width,view.height)==tuple(get(a) for a in [0x487eec,0x6962f0,0x696300,0x6962c8])
    run(0x42df44,n,n+3)
    lib.render_allocate(C.byref(view),n,n+3)
    assert view.end-view.base==get(0x6962f0)-dst and view.owned==get(0x487ef0)
    run(0x42dfa8)
    lib.render_release(C.byref(view))
    assert not view.base and not get(0x487eec) and view.owned==get(0x487ef0)==0
    run(0x431698,n)
    lib.texture_allocate(C.byref(pages),n)
    assert pages.size==get(0x6962fc) and pages.used==get(0x6962f8)
    pages.used=n-1
    put(0x6962f8,n-1)
    run(0x431674)
    lib.texture_back(C.byref(pages))
    assert pages.used==get(0x6962f8)
    run(0x43168c)
    lib.texture_reset(C.byref(pages))
    assert pages.used==get(0x6962f8)
C.CDLL(None).free(P(pages.data))
faces = C.create_string_buffer(4+128*64)
put(obj,0)
for i in range(64):
    rec = rng.randbytes(128)
    u.mem_write(raw,rec)
    run(0x431a94,obj,raw)
    lib.append_face(faces,rec)
    assert faces.raw[:4+128*(i+1)]==u.mem_read(obj,4+128*(i+1))
print('Buffer, page and face operations passed')

IO = C.CFUNCTYPE(I,I,P,U)
class File(C.Structure):
    _fields_ = [('cursor',P),('count',I),('base',P),('flags',U),('handle',I),
                ('capacity',I),('read',IO),('write',IO),('fallback',C.c_ubyte)]
@IO
def read(handle,p,n):
    global cpos
    piece = data[cpos:cpos+n]
    C.memmove(p,piece,len(piece))
    cpos += len(piece)
    return len(piece)
write_limit = None
def transfer(log,target,data):
    log.append(len(data))
    n = len(data) if write_limit is None else min(write_limit,len(data))
    if n>0: target.extend(data[:n])
    return n

@IO
def write(handle,p,n):
    return transfer(c_calls,actual,C.string_at(p,n))

restored=False
def host(cpu,a,size,unused):
    global pos
    if a==0x42d74c and restored: return
    ax,dx,bx = [cpu.reg_read(i) for i in (AX,DX,BX)]
    result = 0
    if a==0x434237:
        piece = data[pos:pos+bx]
        if piece: u.mem_write(dx,piece)
        result = len(piece)
        pos += result
    elif a==0x434802:
        result = transfer(x_calls,expected,u.mem_read(dx,bx))
    elif a==0x434763: result = pos
    elif a==0x42d1c0: result = obj if exists else 0
    elif a==0x42d74c: pos = len(data) if bx==2 else dx
    elif a==0x42dd98: result = pos
    elif a==0x42d2ac:
        if dx: u.mem_write(ax,data[:dx])
        result = int(dx>0)
    elif a==0x42d9b9:
        expected.extend(u.mem_read(ax,dx))
        result = int(dx>0)
    cpu.reg_write(AX,result)
def hook(a):
    u.mem_write(a,b'\xc3')
    u.hook_add(UC_HOOK_CODE,host,begin=a,end=a)
for a in (0x434237,0x434802,0x434763,0x436df9): hook(a)
u.mem_write(0x766000,b'\xc3')
for a in (0x488184,0x488188): put(a,0x766000)
u.mem_write(0x433cca,b'\xc3')
def setup(flags,capacity=64):
    global f,storage,pos,cpos,expected,actual,c_calls,x_calls
    c_calls,x_calls = [],[]
    pos = cpos = 0
    expected,actual = bytearray(),bytearray()
    storage = C.create_string_buffer(capacity)
    base = C.addressof(storage)
    f = File(base,0,base,flags,5,capacity,read,write)
    u.mem_write(obj,struct.pack('<6I',buf,0,buf,flags,5,capacity))
    u.mem_write(buf,bytes(capacity))
def state():
    assert (f.cursor-f.base,f.count,f.flags,cpos)==(get(obj)-buf,get(obj+4),get(obj+12),pos)
for count in (0,1,15,63):
    for delta in range(-33,69):
        setup(17,128)
        put(obj,buf+32)
        put(obj+4,count)
        f.cursor += 32
        f.count = count
        assert run(0x42d70a,delta,obj)==lib.seek_buffer(C.byref(f),delta)
        state()
        for dirty in (0,4096):
            put(obj+12,1|dirty)
            f.flags = 1|dirty
            pos = 128
            assert run(0x42dd98,obj)==lib.buffered_position(C.byref(f),pos)
print('Seek and tell passed')
for n in [0,1,2,7,16,64,128,513]:
    data = (b'\r\nabc\rxy\x1a'+rng.randbytes(513))[:n]
    for flags in [1,65,1089]:
        for addr,fn in [(0x42d90d,lib.stream_refill),(0x42d8de,lib.stream_fetch),
                        (0x42d840,lib.stream_get_char)]:
            setup(flags,7)
            for _ in range(12):
                x = run(addr,obj)
                y = fn(C.byref(f))
                assert x==y,(hex(addr),x,y)
                state()
        for width in [1,3,16]:
            for count in [0,3,24,42]:
                setup(flags,32)
                out = C.create_string_buffer(width*count+1)
                u.mem_write(raw,out.raw)
                x = run(0x42d2ac,raw,width,count,obj)
                y = lib.stream_read_items(out,width,count,C.byref(f))
                assert x==y,(flags,width,count,x,y)
                state()
                assert out.raw==u.mem_read(raw,len(out))
print('Reads passed')
for flags in [2,66,514,1026]:
    setup(flags,31)
    for c in range(256):
        assert run(0x42db9f,c,obj)==lib.stream_put_char(c,C.byref(f))
        state()
        assert expected==actual
        assert u.mem_read(buf,f.count)==storage.raw[:f.count]
for flags in [2,66]:
    for n in range(32):
        setup(flags,128)
        data = (b'abc\ndef'*8)[:n]
        if data: u.mem_write(raw,data)
        assert run(0x42d9b9,raw,1,n,obj)==lib.stream_write_items(data,1,n,C.byref(f))
        state()
        assert u.mem_read(buf,f.count)==storage.raw[:f.count]
# Use the real 4342b5 flush and 4341c0 buffer setup. Intercept only
# descriptor writes, console detection, malloc, locking and errno services.
put(0x488180,0x766010)
u.mem_write(0x766010,b'\xb8'+struct.pack('<I',0x766100)+b'\xc3')
write_cases = 0
def compare_write(flags,capacity,width,count,pending=0,lazy=False):
    global write_cases
    setup(flags,capacity)
    start = buf
    if lazy:
        put(obj,0)
        put(obj+8,0)
        f.base = f.cursor = None
        start = dst
    elif pending:
        prefix = bytes(range(1,pending+1))
        u.mem_write(buf,prefix)
        C.memmove(f.base,prefix,pending)
        put(obj,buf+pending)
        put(obj+4,pending)
        f.cursor += pending
        f.count = pending
        put(obj+12,flags|4096)
        f.flags |= 4096
    data = (b'abc\ndef'*1024)[:width*count]
    if data: u.mem_write(raw,data)
    x = run(0x42d9b9,raw,width,count,obj)
    y = lib.stream_write_items(data,width,count,C.byref(f))
    case = (flags,capacity,width,count,pending,lazy,write_limit)
    assert x==y,(case,x,y)
    assert x_calls==c_calls and expected==actual,(case,x_calls,c_calls)
    assert (f.cursor-f.base,f.count,f.flags,f.capacity)==(
        get(obj)-start,get(obj+4),get(obj+12),get(obj+20)),case
    assert u.mem_read(start,f.count)==C.string_at(f.base,f.count),case
    if lazy: C.CDLL(None).free(P(f.base))
    write_cases += 1

for flags in [1,2,66,514,578,1026,1090,50,114]:
    for width,count in [(0,5),(3,0),(1,30),(1,31),(4,8),(1,511),(2,256),(3,171),(8,132)]:
        for pending in (0,7):
            compare_write(flags,31,width,count,pending)
for flags in [2,66,514,1026,1090]:
    compare_write(flags,0,3,51,lazy=True)
    for write_limit in (13,0,-1):
        for pending in (0,14):
            compare_write(flags,32,5,111,pending)
    write_limit = None
print('Writes passed',write_cases,'additional cases')
for a in [0x42d1c0,0x42d74c,0x42dd98,0x42d2ac,0x42d9b9,0x42d4ab]: hook(a)
u.ctl_flush_tb()
for n in [0,1,63,1024]:
    path = Path(tmp.name)/'binary'
    data = rng.randbytes(n)
    expected = bytearray()
    if n: u.mem_write(raw,data)
    exists = True
    assert run(0x430e04,0,raw,n)==lib.binary_save(bytes(path),data,n)
    assert path.read_bytes()==expected==data
    assert run(0x430d58)==lib.binary_size(bytes(path))
    out = C.create_string_buffer(n+1)
    assert run(0x430d9c,0,raw)==lib.binary_load(bytes(path),out)
    assert u.mem_read(raw,n)==out.raw[:n]
print('Binary helpers passed')

# Restore the original routines from the PE after the file service tests.
def restore(a,n):
    start = a-0x410000+1024
    u.mem_write(a,pe[start:start+n])
    u.ctl_flush_tb()
restored=True
restore(0x42d74c,244)
restore(0x42dd98,81)
hook(0x43439f)
u.mem_write(0x42f404,b'\xc2\x04\x00')
for vertices in [3,4]:
    for k in range(64):
        coords = (C.c_float*(vertices*3))(*(rng.uniform(-1000,1000) for _ in range(vertices*3)))
        u.mem_write(stack+4,bytes(coords))
        u.mem_write(0x5fcb60,bytes(128))
        rec = C.create_string_buffer(128)
        assert run(0x43177c if vertices==3 else 0x4318d8,arg=get(stack+4))==0x5fcb60
        lib.make_face(rec,coords,vertices)
        assert rec.raw==u.mem_read(0x5fcb60,128),(vertices,rec.raw.hex(),bytes(u.mem_read(0x5fcb60,128)).hex())
        x,y,z = [rng.randrange(500) for _ in range(3)]
        u.mem_write(0x601a60,rec.raw)
        run(0x430e40,x,y,z)
        lib.marker_triangle(rec,x,y,z)
        assert rec.raw==u.mem_read(0x601a60,128)
print('Face constructors passed')
for amount in range(-100,101):
    values = (I*3)(*rng.randbytes(3))
    u.mem_write(raw,bytes(values))
    run(0x432c04,raw,raw+4,raw+8,amount)
    lib.contrast_rgb(values,amount)
    assert bytes(values)==u.mem_read(raw,12),(amount,list(values),struct.unpack('<iii',u.mem_read(raw,12)))
print('RGB contrast passed')
palette = rng.randbytes(768)
u.mem_write(raw,palette)
put(0x487f04,dst)
table = C.create_string_buffer(4096)
run(0x432618,raw,100,252)
lib.shade_table(table,palette,100,252)
assert table.raw==u.mem_read(dst,4096)
lib.shade_range.restype = P
lib.shade_range.argtypes = [P,P,I,I,I,I,I,I]
put(0x487f04,0)
ptr = None
# Destination indices are independent of the byte window copied into the mask.
ranges = [(85,255,33,8,24,33),(100,252,256,0,0,256),(0,0,0,0,0,0),
          (50,63,1,255,765,1),(120,244,32,12,31,57),(75,255,51,0,0,0),
          (-25,128,8,248,744,8),(100,255,256,0,12,18)]
for percent,maximum,count,first,offset,colors in ranges:
    put(stack+8,offset)
    put(stack+12,colors)
    assert run(0x4328b0,raw,percent,maximum,count,first)==dst
    result = lib.shade_range(ptr,palette,percent,maximum,count,first,offset,colors)
    assert result and (not ptr or ptr==result)
    ptr = result
    assert C.string_at(ptr,4096)==u.mem_read(dst,4096),(percent,maximum,count,first,offset,colors)
C.CDLL(None).free(P(ptr))
print('Shade tables passed',len(ranges),'range cases')
for n in range(128):
    text = bytes(rng.randrange(1,255) for _ in range(n))+b'\0'
    out = C.create_string_buffer(n+1)
    u.mem_write(raw,text)
    assert run(0x42dc62,buf,raw)==buf
    lib.copy_text(out,text)
    assert out.raw==u.mem_read(buf,n+1)
    assert run(0x42dc81,buf)==lib.text_length(out)
    assert run(0x42dd80,buf,211,n)==buf
    lib.fill_bytes(out,211,n)
    assert out.raw==u.mem_read(buf,n+1)
print('Text and memory primitives passed')

# Script the host for descriptor-level file and heap policies.
class Node(C.Structure):
    _fields_ = [('next',P),('file',P)]
class FS(C.Structure):
    _fields_ = [(name,P) for name in 'active available open close tell seek remove release prepare allocate mode'.split()]
F = C.CFUNCTYPE
addr = C.addressof
setup(0)
node = Node(None,addr(f))
log = []
callbacks = [
    F(I,C.c_char_p,U,I,I)(lambda path,access,sharing,perm: log.append((access,sharing,perm)) or 7),
    F(I,I)(lambda fd:log.append('close') or 0),
    F(I,I)(lambda fd:100),
    F(I,I,I,I)(lambda fd,offset,origin:log.append(('seek',offset,origin)) or 0),
    F(None,P)(lambda file:log.append('remove')),
    F(None,P)(lambda file:log.append('release')),
    F(None,P)(lambda file:log.append('prepare')),
    F(P)(lambda:addr(f)),
    F(U,C.c_char_p)(lambda mode:{b'rb':65,b'wb':66,b'a':130}.get(mode,0))]
fs = FS(None,addr(node),*(C.cast(cb,P) for cb in callbacks))
for fn in (lib.open_shared,lib.open_binary_file,lib.reuse_stream,lib.reopen_file):
    fn.restype=P
assert lib.close_registered(C.byref(fs),C.byref(f))==-1
assert lib.reuse_stream(C.byref(fs),C.byref(f))==addr(f)
assert fs.active==addr(node) and not fs.available
assert not lib.open_shared(C.byref(fs),b'path',b'?',3)
assert lib.open_shared(C.byref(fs),b'path',b'rb',3)==addr(f)
assert log==[(512,3,0),'prepare']
f.count=8
log.clear()
assert lib.reopen_file(C.byref(fs),C.byref(f),b'path',b'wb')==addr(f)
assert log==[('seek',92,0),'close',(609,0,384),'prepare']
log.clear()
assert lib.close_registered(C.byref(fs),C.byref(f))==0
assert log==[('seek',100,0),'close','release']
f.flags=0
log.clear()
assert lib.open_binary_file(C.byref(fs),b'path',b'a')==addr(f)
assert log==[(305,0,384),('seek',0,2),'prepare']
f.flags|=2048
assert lib.discard_stream(C.byref(fs),C.byref(f),0)==0
assert log[-2:]==['remove','release']
for origin in [0,1,2]:
    for delta in [-12,-2,0,7,42,95,105]:
        setup(17)
        f.count=10
        f.cursor+=7
        put(obj,buf+7)
        put(obj+4,10)
        pos=100
        log.clear()
        assert lib.stream_seek(C.byref(f),delta,origin,callbacks[2],callbacks[3])==0
        assert run(0x42d74c,obj,delta,origin)==0
        assert get(obj)-buf==f.cursor-f.base and get(obj+4)==f.count
print('Open, reopen and close policy tests plus x86 seeks passed')

class Arena(C.Structure):
    _fields_ = [('start',C.c_size_t),('next',P),('largest',U)]
class Heap(C.Structure):
    _fields_ = [('first',P),('current',P),('last',P),('maximum',U),('busy',I),
                ('take',P),('put',P),('grow',P),('retry',P)]
second = Arena(2000,None,256)
first = Arena(1000,addr(second),80)
steps = []
hooks = [F(P,P,U)(lambda a,n:steps.append(n) or (2048 if a==addr(second) and n<=256 else None)),
         F(None,P,P)(lambda a,p:steps.append((a,p))),F(I,U)(lambda n:0),F(I,U)(lambda n:0)]
heap = Heap(addr(first),None,None,0,0,*(C.cast(cb,P) for cb in hooks))
for n,size in [(1,12),(83,84),(128,128)]:
    assert lib.heap_take(C.byref(heap),n)==2048 and steps[-1]==size
assert heap.current==addr(second) and heap.maximum==80
for n in (0,257,0xffffffff): assert not lib.heap_take(C.byref(heap),n)
for a,p in [(first,1500),(second,2300),(second,2500)]:
    lib.heap_return(C.byref(heap),P(p))
    assert steps[-1]==(addr(a),p) and heap.last==addr(a)
reported = I()
errors = []
error = F(None,C.c_char_p,I)(lambda msg,n:errors.append((msg,n)))
for _ in range(3): lib.pure_virtual(C.byref(reported),error)
assert errors==[(b'pure virtual function called!',1)]
out = C.create_string_buffer(32)
assert lib.format_string(out,b'%s:%d',b'item',12)==7 and out.value==b'item:12'
print('Heap policy, virtual error guard and formatted text tests passed')
