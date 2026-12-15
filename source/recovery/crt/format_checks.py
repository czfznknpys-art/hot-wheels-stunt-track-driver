"""Exercise the actual game format literals on both implementations."""
import ctypes as c
import re
from random import Random
from struct import pack,unpack


def check_output(x,lib):
    rng=Random(0x433a41)
    directory,result=0x680000,0x681000
    # Run the retail startup hook installing the Watcom float formatter.
    x.run(0x4368dc)
    formats = [0x855c,0x8563,0x858a,0x8592,0x859a,0x85a2,0x85aa,0x85b2,0x85ba,0x85c2,
               0x8821,0x882f,0x8844,0x889c,0x88b3,0x88c9,0x8906,0x8943,0x8995,0x89a1,
               0x89ef,0x8a55,0x8b97,0x8bac,0x8c00,0x8c0f,0x8c28,0x8c34,
               0x8cdf,0x8ce3,0x8ce7,0x8ceb,0x91cc]
    for offset in formats:
        addr=0x480000+offset
        fmt=x.text(addr)
        assert b'%' in fmt
        for trial in range(32):
            words=[]
            args=[]
            for code in re.findall(rb'%[0-9.]*([scdf])',fmt):
                if code==b's':
                    value=rng.choice([b'DATA',b'MENUDATA',b'D:\\GAME',b'',b'player 1'])
                    loc=directory+64*len(args)
                    x.u.mem_write(loc,value+b'\0')
                    words.append(loc)
                    args.append(value)
                elif code==b'f':
                    value=rng.randint(-1024,1024)/65536 if trial%2 else rng.uniform(-999,999)
                    if trial<8: value=(trial*2+1)/128
                    words.extend(unpack('<II',pack('<d',value)))
                    args.append(c.c_double(value))
                else:
                    value=trial if trial<16 else rng.randint(-0x80000000,0x7fffffff)
                    words.append(value)
                    args.append(value)
            dst=c.create_string_buffer(512)
            n=lib.crt_format(dst,fmt,*args)
            count=x.run(0x433a41,0,0,0,0,result,addr,*words)
            assert n==count and dst.raw[:n+1]==x.u.mem_read(result,count+1), (fmt,args,n,dst.raw[:n+1],count,x.text(result))
    print(len(formats)*32,'x86 formatted output comparisons passed across',len(formats),'game literals')


def check_input(x,lib):
    class File(c.Structure):
        _fields_=[('cursor',c.c_void_p),('count',c.c_uint32),('buffer',c.c_void_p),
                  ('flags',c.c_uint32),('fd',c.c_int),('size',c.c_uint32),
                  ('fallback',c.c_uint8*2)]
    def eof(_):
        x.put(file+4,0)
        x.put(file+12,x.get(file+12)|16)
        return -1
    x.intercept(0x42d8de,eof)
    rng=Random(0x433945)
    file,src,dst=0x690000,0x691000,0x692000
    # Zeroed CrtStreams uses the preloaded buffer reader.
    streams=c.create_string_buffer(4096)
    def compare(addr,raw,flags=1):
        fmt=x.text(addr)
        x.u.mem_write(src,raw+bytes(512-len(raw)))
        x.u.mem_write(dst,bytes(512))
        x.u.mem_write(file,pack('<IIIIII',src,len(raw),src,flags,3,512))
        n=x.run(0x433945,0,0,0,0,file,addr,dst,dst+256)
        data=c.create_string_buffer(raw,512)
        out=c.create_string_buffer(512)
        base=c.addressof(data)
        f=File(base,len(raw),base,flags,3,512)
        args=(c.c_void_p*2)(c.addressof(out),c.addressof(out)+256)
        matches=lib.crt_scan(streams,c.byref(f),fmt,args)
        assert matches&0xffffffff==n,(raw,fmt,matches,n)
        assert out.raw==x.u.mem_read(dst,512),(raw,fmt,out.value,x.text(dst))
        assert (f.cursor-base,f.count,f.flags)==(x.get(file)-src,x.get(file+4),x.get(file+12)),(raw,fmt,f.cursor-base,f.count,f.flags,x.get(file)-src,x.get(file+4),x.get(file+12))
    for addr in (0x48853a,0x488543):
        assert x.text(addr)==b'%s %s\n'
        for i in range(256):
            token=lambda: bytes(rng.choices(b'ABCDEFabcdef_0123456789:.',k=rng.randrange(1,60)))
            spaces=lambda: rng.choice([b' ',b'\t',b'\r\n',b'\n',b'  \t'])
            raw=rng.choice([b'',spaces()])+token()+spaces()+token()
            raw+=rng.choice([b'',spaces(),spaces()+token(),b'\x1a',b'\r\n\r\nfile'])
            if i<5: raw=[b'',b'\r\n',b'one',b'one ',b'a b c\n'][i]
            compare(addr,raw)
    print('512 x86 scanner comparisons passed across both game input formats')
    x.clear()


def check_wide(x,lib):
    rng=Random(0x434b77)
    src,fmt,dst=0x695000,0x696000,0x697000
    for trial in range(128):
        pattern=rng.choice([b'%ws',b'%ls',b'%.4ls',b'%10ws',b'%-10ls',b'%wS'])
        values=[rng.randrange(1,65536) for _ in range(trial%16)]
        if pattern==b'%wS': values.insert(0,len(values))
        values.append(0)
        data=(c.c_uint16*len(values))(*values)
        x.u.mem_write(src,bytes(data))
        x.u.mem_write(fmt,pattern+b'\0')
        count=x.run(0x433a41,0,0,0,0,dst,fmt,src)
        out=c.create_string_buffer(64)
        n=lib.crt_format(out,pattern,data)
        assert count==n and x.u.mem_read(dst,n+1)==out.raw[:n+1],(trial,pattern,n,count)
    print('128 x86 wide and counted string comparisons passed')
