"""Differential tests of the sound-bank and buffer entry points."""
import ctypes as C
from pathlib import Path
import sys, tempfile, struct, hashlib, subprocess, os
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as AX, UC_X86_REG_EBX as BX,
                              UC_X86_REG_ECX as CX, UC_X86_REG_EDX as DX,
                              UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP)

if not __debug__:
    raise SystemExit("Assertions required")
pe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(pe).hexdigest() == 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850'
root = Path(__file__).resolve().parent
P, I, U = C.c_void_p, C.c_int, C.c_uint
ref = C.byref
class Audio(C.Structure):
    _fields_ = [('a',P),('b',P),('na',U),('nb',U)]
class Buffers(C.Structure):
    _fields_ = [('voices',P),('samples',P),('nv',I),('ns',I),
                ('reserved',I),('enabled',I),('master',I),('ops',P)]
class Group(C.Structure):
    _fields_ = [('clips',I*48),('count',I)]
class Index(C.Structure):
    _fields_ = [('base',I),('last',I),('offset',I*1024),('group',Group*1000)]

u=Uc(UC_ARCH_X86,UC_MODE_32)
u.mem_map(0x400000,0x400000)
u.mem_write(0x410000,pe[1024:1024+177152])
u.mem_write(0x440000,pe[0x2b800:0x75400])
def put(a,n):
    u.mem_write(a,struct.pack('<I',n & 0xffffffff))
def get(a):
    return struct.unpack('<I',u.mem_read(a,4))[0]
def string(a):
    return bytes(u.mem_read(a,64)).split(b'\0')[0]

stream, path, device, vtable = 0x680000,0x680200,0x681000,0x680100
src, out, left, right = 0x690000,0x691000,0x692000,0x693000
voices,samples=0x694000,0x695000
put(0x494030,device)
for j in range(130):
    put(device+j*4,vtable)

def service(cpu,addr,size,tag):
    global pos
    a,b,c,d,sp = [cpu.reg_read(k) for k in (AX,BX,CX,DX,SP)]
    ret = a
    if tag == 'open':
        assert a==path and string(d)==b'rb'
        pos=0
        ret=stream
    elif tag == 'close':
        assert a==stream
        ret=0
    elif tag == 'seek':
        assert a==stream
        pos = d + (pos if b else 0)
        ret=0
    elif tag == 'read':
        assert c==stream
        data=blob[pos:pos+b*d]
        if data: u.mem_write(a,data)
        pos+=len(data)
        ret=len(data)//d if d else 0
    elif tag=='format':
        dst,fmt=get(sp+4),get(sp+8)
        n=string(fmt).count(b'%c')
        u.mem_write(dst,bytes(get(sp+12+4*j) for j in range(n))+b'\0')
    elif tag=='decimal':
        ret=int(string(a))
    elif tag=='voices':
        assert a==0 and d==nvoice*4
        ret=voices
    elif tag=='samples':
        assert a==nsample*4
        ret=samples
    elif tag=='clear':
        assert a in (samples,voices) and d==0
        u.mem_write(a,bytes(b))
    else:
        obj=get(sp+4)
        if tag=='create':
            desc=get(sp+8)
            assert get(sp+16)==0
            native.append((tag,obj,get(desc+4),get(desc+8)))
            put(get(sp+12),device+4)
            ret=error
        elif tag=='lock':
            assert get(sp+8)==get(sp+32)==0
            native.append((tag,obj,get(sp+12)))
            for i,v in enumerate((left,first,right if second else 0,second)):
                put(get(sp+16+i*4),v)
            ret=lock_error
        elif tag=='unlock':
            assert get(sp+8)==left and get(sp+16)==(right if second else 0)
            native.append((tag,obj,get(sp+12),get(sp+20)))
            ret=error
        else:
            native.append((tag,obj))
            ret=error
    cpu.reg_write(AX,ret)

def hook(addr,tag,n=0):
    u.mem_write(addr,b'\xc3' if not n else b'\xc2'+struct.pack('<H',4*n))
    u.hook_add(UC_HOOK_CODE,service,tag,addr,addr)
for addr,tag in [(0x42d1c0,'open'),(0x42d4ab,'close'),(0x42d74c,'seek'),
                 (0x42d2ac,'read'),(0x433a41,'format'),(0x433a71,'decimal'),
                 (0x4339b4,'voices'),(0x42d61b,'samples'),(0x42dd80,'clear')]:
    hook(addr,tag)
for slot,tag,n in [(2,'release',1),(3,'create',4),(11,'lock',8),(18,'stop',1),(19,'unlock',5)]:
    addr=0x6b0000+slot*8
    put(vtable+slot*4,addr)
    hook(addr,tag,n)

def run(entry,a=0,d=0,b=0):
    u.mem_write(0x70ff00,bytes(256))
    put(0x710000,0x780000)
    for reg,v in [(AX,a),(DX,d),(BX,b),(SP,0x710000)]:
        u.reg_write(reg,v)
    u.emu_start(entry,0x780000,count=50000)
    assert u.reg_read(IP)==0x780000 and u.reg_read(SP)==0x710004
    return I(u.reg_read(AX)).value

@C.CFUNCTYPE(None,P)
def release(obj):
    host.append(('release',obj))
@C.CFUNCTYPE(I,P)
def stop(obj):
    host.append(('stop',obj))
    return error
@C.CFUNCTYPE(I,P,U,C.POINTER(Audio))
def lock(obj,n,p):
    host.append(('lock',obj,n))
    p[0]=Audio(C.addressof(buf1),C.addressof(buf2) if second else None,first,second)
    return lock_error
@C.CFUNCTYPE(I,P,C.POINTER(Audio))
def unlock(obj,p):
    host.append(('unlock',obj,p[0].na,p[0].nb))
    return error
@C.CFUNCTYPE(I,P,U,U,C.POINTER(P))
def create(obj,flags,n,p):
    host.append(('create',obj,flags,n))
    p[0]=device+4
    return error
ops=(P*5)(*[C.cast(f,P) for f in (release,stop,lock,unlock,create)])
libc=C.CDLL(None)
libc.ftell.argtypes=[P]
libc.free.argtypes=[P]
libc.fseek.argtypes=[P,C.c_long,I]

def file_test(case):
    global blob,pos
    n=case%16+1
    bank=bytearray(128+4*n)
    struct.pack_into('<I',bank,124,n)
    for j in range(n):
        struct.pack_into('<I',bank,128+4*j,len(bank))
        bank.extend(bytes(16)+('snd_%03d%d.wav'%(j//3,j%3)).encode()+struct.pack('<i',case*31+j))
    blob=bytes(bank)
    file.write_bytes(blob)
    idx=Index()
    idx.base=0x7ffffffb if case==95 else case
    put(0x5b45cc,idx.base)
    u.mem_write(0x5b45d0,bytes(4096))
    u.mem_write(0x5b55e4,bytes(12*972))
    assert run(0x416430,path)==lib.bank_register(ref(idx),filename)==n
    assert get(0x5b45c8)==idx.last
    for j in range(12):
        assert get(0x5b59a4+972*j)==idx.group[j].count
        for k in range(4):
            assert get(0x5b55e4+972*j+20*k)==(idx.group[j].clips[k]&0xffffffff)
    run(0x4165bc,path)
    lib.bank_base(ref(idx),filename)
    assert get(0x5b45cc)==idx.base==n
    assert run(0x416624,path)==stream
    fp=P(lib.bank_open(filename))
    assert fp.value
    assert run(0x416324,stream)==lib.bank_header_count(fp)==n
    run(0x416358,stream,n)
    lib.bank_offsets(fp,n,ref(idx))
    assert bytes(u.mem_read(0x5b45d0,4*n))==bytes(idx.offset)[:4*n]
    assert pos==libc.ftell(fp)
    assert run(0x416664,stream)==lib.bank_count(fp)
    assert run(0x416634,stream)==lib.bank_read_word(fp)
    j=case%n
    assert run(0x4166bc,stream,j)==lib.bank_seek_clip(fp,j)==case*31+j
    assert pos==libc.ftell(fp)
    assert run(0x4166b0,stream)==lib.bank_close(fp)==1
    fmt=bytes(range(16))
    wave=bytearray(struct.pack('<I4s4sI',40,b'WAVE',b'fmt ',16)+fmt+b'data'+struct.pack('<I',case))
    if case%4==1: wave[(4,8,32)[case%3]]=0
    if case%4==2: wave=wave[:case%40]
    blob=bytes(wave)
    file.write_bytes(blob)
    pos=0
    fp=P(lib.bank_open(filename))
    dst=C.create_string_buffer(64)
    u.mem_write(0x5b451c,bytes(24))
    assert run(0x4167ac,stream)==lib.bank_read_wave(fp,dst)
    assert pos==libc.ftell(fp) and bytes(u.mem_read(0x5b451c,24))==dst.raw[:24]
    libc.fseek(fp,0,0)
    pos=0
    u.mem_write(out,dst.raw)
    assert run(0x416790,stream,out,case%48)==lib.bank_read_block(fp,dst,case%48)
    assert bytes(u.mem_read(out,64))==dst.raw
    assert run(0x416634,stream)==lib.bank_read_word(fp)
    lib.bank_close(fp)

def buffer_test(case):
    global nvoice,nsample,first,second,lock_error,error,native,host,buf1,buf2,blob,pos
    native,host=[],[]
    error=int(case%5==0)
    lock_error=int(case%7==0)
    b=Buffers(ops=C.addressof(ops))
    for va in (0x5b4534,0x5b4538,0x5b45c0,0x5b45c4,0x5b55d4):
        put(va,0)
    u.mem_write(voices,bytes(132))
    u.mem_write(samples,bytes(516))
    nvoice,nsample=32,128
    if case%2:
        nvoice,nsample=case%31+1,case%123+5
        for _ in range(2):
            assert run(0x416140,nvoice)==lib.bank_allocate_voices(ref(b),nvoice)
            assert run(0x4161cc,nsample)==lib.bank_allocate_samples(ref(b),nsample)
    assert run(0x416220)==lib.bank_init(ref(b))==1
    assert (b.nv,b.ns,b.reserved)==(get(0x5b45c4),get(0x5b45c0),get(0x5b55d4))
    run(0x416218,case)
    run(0x4162d8,case+1)
    lib.bank_enable(ref(b),case)
    lib.bank_master(ref(b),case+1)
    assert (b.enabled,b.master)==(get(0x480340),get(0x480344))
    for p,n,va in [(b.voices,nvoice,voices),(b.samples,nsample,samples)]:
        slots=(P*n).from_address(p)
        assert not any(slots) and not any(u.mem_read(va,n*4))
        for i in range(n):
            if i%3:
                slots[i]=device+4*i
                put(va+i*4,slots[i])
    for i in (-1,0,1,nvoice,nvoice+1):
        assert run(0x4162a4,i)==lib.bank_stop(ref(b),i)
    for i in (-1,0,1,nsample,nsample+1):
        assert run(0x416754,i)==lib.bank_release_sample(ref(b),i)
    run(0x416184)
    lib.bank_release_samples(ref(b))
    assert not any(slots) and not any(u.mem_read(samples,512))
    libc.free(b.voices)
    libc.free(b.samples)
    n=case+5
    assert run(0x4168f0,n)==(lib.create_sound_buffer(ref(ops),P(device),n) or 0)
    first=n if case%2 else n//2
    second=n-first
    for entry in (0x416930,0x416b00):
        buf1=C.create_string_buffer(128)
        buf2=C.create_string_buffer(128)
        u.mem_write(left,bytes(128))
        u.mem_write(right,bytes(128))
        blob=bytes(range(n))
        if entry==0x416930:
            if case%3==1: blob=blob[:-3]
            file.write_bytes(blob)
            fp=P(lib.bank_open(filename))
            pos=0
            expected=run(entry,stream,device,n)
            got=lib.bank_stream_buffer(ref(ops),fp,P(device),n)
            assert pos==libc.ftell(fp)
            lib.bank_close(fp)
        else:
            u.mem_write(src,blob)
            expected=run(entry,src,device,n)
            got=lib.bank_copy_buffer(ref(ops),blob,P(device),n)
        assert expected==got,(case,hex(entry),expected,got)
        assert native==host,(case,native,host)
        assert bytes(u.mem_read(left,128))==buf1.raw and bytes(u.mem_read(right,128))==buf2.raw

with tempfile.TemporaryDirectory() as directory:
    so=Path(directory)/'bank.so'
    subprocess.run([os.environ.get('CC','cc'),'-O2','-std=c11','-Wall','-Wextra','-Werror',
                    '-pedantic','-shared','-fPIC',root/'bank.c','-o',so],check=True)
    lib=C.CDLL(str(so))
    lib.bank_open.restype=P
    lib.create_sound_buffer.restype=P
    file=Path(directory)/'sample.tid'
    filename=os.fsencode(file)
    u.mem_write(path,filename+b'\0')
    for case in range(96):
        file_test(case)
        buffer_test(case)
    print('carmath: 96 sound bank and buffer scenarios passed')
