"""DirectDraw callbacks for 0041450c, using isolated synthetic COM objects."""
import ctypes as C
import struct
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as A, UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP

def check_display(u,lib,put,run):
    draw,extended,front,back,palette,old,new=objects=[0x730000+4*i for i in range(7)]
    vtable=0x730100
    put(draw,*([vtable]*len(objects)))
    query,retain,release,surface,attach,cooperate,mode,box,cursor,timer,destroy=range(0x731000,0x7310b0,16)
    for slot,target in [(0,query),(1,retain),(2,release),(6,surface),(12,attach),(20,cooperate),(21,mode)]:
        put(vtable+4*slot,target)
    for address,target in [(0x6a0184,box),(0x6a019c,cursor),(0x6a0178,timer),(0x6a016c,destroy)]:
        put(address,target)
    create,log,terminate,discard,alloc=0x43b302,0x41c1e4,0x4338a7,0x42dce7,0x42d61b
    def word(addr):
        return struct.unpack('<I',u.mem_read(addr,4))[0]
    def string(addr):
        return bytes(u.mem_read(addr,100)).split(b'\0')[0]
    def api(uc,pc,size,ctx):
        nonlocal attempts
        stack=u.reg_read(SP)
        ret,o,arg,out=struct.unpack('<IIII',u.mem_read(stack,16))
        pop=0
        rc=0
        if pc==create:
            assert out==0
            pop=3
            attempts+=1
            actions.extend([3,o])
            put(arg,draw)
        elif pc==query:
            pop=3
            actions.extend([4,o,*u.mem_read(arg,16)])
            put(out,extended)
        elif pc==cooperate:
            pop=3
            actions.extend([5,o,arg,out])
            rc=int(attempts==fail_coop)
        elif pc==mode:
            pop=6 if o==extended else 4
            actions.extend([6,*struct.unpack('<'+'I'*pop,u.mem_read(stack+4,pop*4))])
            rc=int(attempts<=fail_modes)
        elif pc==release:
            pop=1
            actions.extend([1,o])
        elif pc==surface:
            pop=4
            assert word(stack+16)==0
            actions.extend([7,o,*struct.unpack('<27I',u.mem_read(arg,108))])
            rc=fail_surface
            if not rc: put(out,front)
        elif pc==attach:
            pop=3
            actions.extend([8,o,word(arg)])
            rc=fail_attach
            if rc==2: put(0x5b4484,480)
            if not rc: put(out,back)
        elif pc==retain:
            pop=1
            actions.extend([9,o])
        elif pc==discard:
            actions.extend([10,u.reg_read(A)])
        elif pc==alloc:
            actions.extend([11,u.reg_read(A)])
            rc=new
        elif pc==log:
            actions.extend([2,0,*string(o)])
        elif pc==box:
            assert o==42 and string(out)==b'Oh, rats!' and word(stack+16)==0
            pop=4
            actions.extend([2,1,*string(arg)])
        elif pc==cursor:
            assert o==1
            pop=1
            actions.extend([2,2])
        elif pc==timer:
            assert (o,arg)==(42,1)
            pop=2
            actions.extend([2,3])
        elif pc==destroy:
            assert o==42
            pop=1
            actions.extend([2,4])
        elif pc==terminate:
            assert u.reg_read(A)==1
            actions.extend([2,5])
            ret=0x750000
        else:
            raise AssertionError(hex(pc))
        u.reg_write(A,rc)
        u.reg_write(SP,stack+4+4*pop)
        u.reg_write(IP,ret)
    for pc in [create,log,terminate,discard,alloc,query,retain,release,surface,attach,
               cooperate,mode,box,cursor,timer,destroy]:
        u.hook_add(UC_HOOK_CODE,api,begin=pc,end=pc)
    cases=[]
    for w,h in [(320,240),(640,240),(640,480),(320,200),(800,600)]:
        cases.append((w,h,0,0,0,0,1))
        for fail in range(4 if h==240 else 1):
            cases.extend([(w,h,fail,0,0,0,0),(w,h,fail,fail+1,0,0,0),
                          (w,h,fail,0,1,0,0)])
            if h!=480:
                cases.extend((w,h,fail,0,0,attach_status,0) for attach_status in (1,2))
        cases.append((w,h,4,0,0,0,0))
    for case in cases:
        w,h,fail_modes,fail_coop,fail_surface,fail_attach,cached=case
        put(0x4b444c,42)
        put(0x480328,1)
        put(0x4b4458,1,draw,extended,front,0)
        put(0x4b4474,palette)
        put(0x5b4478,0,0,w*cached,h*cached)
        put(0x5b4490,0,0,0,0,old)
        attempts=0
        actions=[]
        run(0x41450c,a=w,d=h)
        for addr,n in [(0x5b4478,4),(0x5b4490,4),(0x4b445c,4),(0x4b4474,1),(0x5b44a0,1)]:
            actions.extend(word(addr+4*j) for j in range(n))
        trace=(C.c_int*1024)()
        count=lib.display_case(trace,*case)
        actual=trace[:count]
        assert actions==actual,(case,actions,actual)
    print(len(cases),'DirectDraw negotiation and cleanup comparisons PASS')
