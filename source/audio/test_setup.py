"""DirectSound setup comparisons called by check.py."""
import ctypes as C
import struct
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as AX, UC_X86_REG_EBX as BX,
    UC_X86_REG_EDX as DX, UC_X86_REG_ESP as SP)

P, U, F = C.c_void_p, C.c_uint, C.CFUNCTYPE
class Lock(C.Structure):
    _fields_ = [('first',P),('second',P),('na',U),('nb',U)]
class Setup(C.Structure):
    _fields_ = [('ctx',P),('release',F(None,P,P)),('create',F(P,P,U,U,P)),
                ('rewind',F(None,P,P)),('lock',F(C.c_int,P,P,U,C.POINTER(Lock))),
                ('unlock',F(None,P,P,C.POINTER(Lock)))]

def compare(files,lib,u,write,read,run):
    device,buffer,table,slots = 0x700100,0x700200,0x700300,0x700400
    first,second,packed = 0x720000,0x760000,0x7b0000
    write(device,table)
    write(buffer,table)
    write(0x494030,device)
    write(0x494034,buffer)
    write(0x4940d0,0)
    write(0x5b4538,slots)
    write(0x5b45c0,100)
    u.mem_write(0x494091,b'\1')
    write(0x49407c,0)
    # Host services: file reads, packed stream loader, DirectSound methods.
    def service(cpu,addr,size,user):
        nonlocal pos
        ax,dx,bx,sp = [cpu.reg_read(r) for r in (AX,DX,BX,SP)]
        result = 0
        if addr==0x42d1c0:
            pos = 0
            result = 1
        elif addr==0x42d74c:
            pos = dx
        elif addr==0x42d2ac:
            chunk = data[pos:pos+dx*bx]
            if chunk: u.mem_write(ax,chunk)
            pos += len(chunk)
            result = len(chunk)//dx
        elif addr==0x42d61b:
            result = 0x7d0000 if ax==128 else 0x7e0000
            u.mem_write(result,bytes(ax))
        elif addr==0x412b5c:
            write(packed,len(data)-44)
            u.mem_write(packed+4,data[44:44+16384])
            result = packed
        elif addr not in (0x42d4ab,0x42dce7):
            op = (addr-0x701000)//16
            def arg(i): return read(sp+4*i)
            result = int(op==failure)
            if op==3:
                ref.append((3,read(arg(2)+4),read(arg(2)+8),bytes(u.mem_read(0x5b451c,16))))
                write(arg(3),buffer)
            if op in (2,13): ref.append((op,))
            if op==11:
                assert arg(2)==0 and arg(8)==0
                n = arg(3)
                ref.append((11,n))
                a = n//2 if split else n
                for i,v in enumerate([first,a,second if split else 0,n-a]):
                    write(arg(4+i),v)
            if op==19:
                ref.append((19,bytes(u.mem_read(arg(2),arg(3))),bytes(u.mem_read(arg(4),arg(5))) if arg(4) and arg(5) else b''))
        cpu.reg_write(AX,result)
    def hook(addr,n):
        u.mem_write(addr,struct.pack('<BH',0xc2,n*4))
        u.hook_add(UC_HOOK_CODE,service,begin=addr,end=addr)
    for addr in [0x42d1c0,0x42d74c,0x42d2ac,0x42d4ab,0x412b5c,0x42d61b,0x42dce7]: hook(addr,0)
    for op,n in [(2,1),(3,4),(11,8),(13,2),(19,5)]:
        addr = 0x701000+16*op
        write(table+op*4,addr)
        hook(addr,n)
    u.ctl_flush_tb()
    scratch = C.create_string_buffer(0x80000)
    def create(ctx,flags,n,fmt):
        got.append((3,flags,n,C.string_at(fmt,16)))
        return None if failure==3 else buffer
    def lock(ctx,b,n,out):
        got.append((11,n))
        a = n//2 if split else n
        out[0] = Lock(C.addressof(scratch),C.addressof(scratch)+a if split else None,a,n-a)
        return failure!=11
    def unlock(ctx,b,out):
        s = out.contents
        got.append((19,C.string_at(s.first,s.na),C.string_at(s.second,s.nb) if s.nb else b''))
    methods = [lambda *_:got.append((2,)),create,lambda *_:got.append((13,)),lock,unlock]
    setup = Setup(None,*(field(fn) for (_,field),fn in zip(Setup._fields_[1:],methods)))
    pos = banks = effects = streams = 0
    def check(x,y):
        assert x==y and got==ref,(name,x,y,[r[:1] for r in ref[:8]],[r[:1] for r in got[:8]])
    for name,data in files:
        if name.endswith(('.TID','.TAD')):
            count = struct.unpack_from('<I',data,124)[0]
            for failure in ([3,11,0] if not banks else [0]):
                got,ref = [],[]
                split = bool(banks%2)
                handles = (P*count)(*[buffer]*count)
                u.mem_write(slots,struct.pack('<I',buffer)*count)
                x = run(0x416bc0,0,0,count,0)
                y = lib.audio_bank_buffers(C.byref(setup),handles,data,len(data),0,count)
                check(x,y)
            banks += 1
            effects += count
        else:
            for failure in ([11,0] if not streams else [0]):
                got,ref = [],[]
                split = bool(streams%2)
                state = C.create_string_buffer(132000)
                u.mem_write(0x4940a4,bytes(44))
                u.mem_write(0x4940d4,bytes(131072))
                x = run(0x412d8c,0,2,0,0)
                y = lib.audio_open_buffer(C.byref(setup),P(buffer),state,data,len(data))
                check(x,y)
                assert state.raw[:24]==u.mem_read(0x4940a4,24)
            if not streams:
                # Exercise short-track padding, then embed that SLAG in
                # a fabricated bank. Disc banks contain only RIFF clips.
                data = data[:40]+struct.pack('<I',512)+data[44:44+128]
                got,ref = [],[]
                split = True
                u.mem_write(0x4940d4,b'X'*131072)
                x = run(0x412d8c,0,3,0,0)
                y = lib.audio_open_buffer(C.byref(setup),P(buffer),state,data,len(data))
                check(x,y)
                assert state.raw[:24]==u.mem_read(0x4940a4,24)
                data = bytes(124)+struct.pack('<II',1,132)+b'TR'+bytes(26)+struct.pack('<I',len(data))+data
                got,ref = [],[]
                handles = (P*1)(buffer)
                write(slots,buffer)
                x = run(0x416bc0,0,0,1,0)
                y = lib.audio_bank_buffers(C.byref(setup),handles,data,len(data),0,1)
                check(x,y)
            streams += 1
    assert (banks,effects,streams)==(43,544,23), (banks,effects,streams)
    print('DirectSound setup:',banks,'banks,',effects,'effects,',streams,'streams')
