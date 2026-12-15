"""Replay the two CRT entry points with deterministic platform services."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_EAX as A, UC_X86_REG_ESP as SP,
                               UC_X86_REG_EIP as IP)

ptr, uint, sint, fn = c.c_void_p, c.c_uint32, c.c_int32, c.CFUNCTYPE


class Startup(c.Structure):
    _fields_ = [('library',sint),('thread',ptr),('environment',ptr),('program',ptr),
                ('command',ptr),('module',ptr),('arguments',ptr),
                ('version_high',c.c_uint8),('version_build',c.c_uint8),('version_low',c.c_uint16)]


class Services(c.Structure):
    _fields_ = [('thread',fn(ptr,ptr)),('handles',fn(None)),('environment',fn(ptr)),
                ('module',fn(None,uint,ptr,uint)),('command',fn(ptr)),('version',fn(uint)),
                ('exit',fn(None,sint))]


CreateFile = fn(sint,c.c_char_p,uint,uint,uint,uint)
LastError = fn(sint)
Publish = fn(sint,uint)
Terminal = fn(sint,sint)
Console = fn(None,sint,sint,sint)


class Open(c.Structure):
    _fields_ = [('mask',uint),('open_file',CreateFile),('last_error',LastError)]


class Files(c.Structure):
    _fields_ = [('api',Open),('handles',ptr),('modes',ptr),('count',uint),('limit',uint),
                ('default_mode',uint),('serial',uint),('error',sint),
                ('publish',Publish),('terminal',Terminal),('console',Console)]


def callbacks(cls,*items):
    return cls(*(typ(cb) if cb is not None else typ() for (_,typ),cb in zip(cls._fields_,items)))


class Retail:
    """Redirect platform calls only. The tested functions execute in full."""
    def __init__(self,u,run):
        self.u, self.run = u,run
        self.hooks = []

    def get(self,p):
        return unpack('<I',self.u.mem_read(p,4))[0]

    def put(self,p,v):
        self.u.mem_write(p,pack('<I',v & 0xffffffff))

    def text(self,p):
        return bytes(self.u.mem_read(p,512)).split(b'\0')[0]

    def intercept(self,pc,func,argc=None):
        def dispatch(u,address,size,data):
            sp = u.reg_read(SP)
            if argc is None:
                value = func(u.reg_read(A))
                extra = 0
            else:
                value = func(*(self.get(sp+4+4*i) for i in range(argc)))
                extra = 4*argc
            if value is not None:
                u.reg_write(A,value & 0xffffffff)
            u.reg_write(IP,self.get(sp))
            u.reg_write(SP,sp+4+extra)
        self.hooks.append(self.u.hook_add(UC_HOOK_CODE,dispatch,begin=pc,end=pc))

    def clear(self):
        for hook in self.hooks:
            self.u.hook_del(hook)
        self.hooks.clear()


def startup(x,lib):
    rng = Random(0x434034)
    thread,command,environment = 0x650000,0x651000,0x652000
    program_name = b'C:\\Program Files\\STUNT.EXE'
    library_name = b'C:\\Program Files\\ENGINE.DLL'
    def init_thread(arg):
        log.append(('thread',arg or 0))
        return 0 if fail else thread
    def handles():
        log.append('std')
    def env():
        log.append('env')
        return environment
    def module_name(module,cap):
        log.append(('module',module,cap))
        return (library_name if module else program_name)+b'\0'
    def module_c(module,dest,cap):
        data = module_name(module,cap)
        c.memmove(dest,data,len(data))
    def module_x(module,dest,cap):
        data = module_name(module,cap)
        x.u.mem_write(dest,data)
        return len(data)-1
    def cmd():
        log.append('cmd')
        return command
    def version_api():
        log.append('version')
        return version
    def alloc(n):
        nonlocal cursor
        address = cursor
        cursor += n
        return address
    def exit_process(status):
        log.append(('exit',status))
    def c_command():
        log.append('cmd')
        return c.addressof(buffer)

    os = callbacks(Services,init_thread,handles,env,module_c,c_command,version_api,exit_process)
    lib.crt_startup.argtypes = [c.POINTER(Startup),c.POINTER(Services),sint,ptr,uint]
    lib.crt_startup_release.argtypes = [c.POINTER(Startup)]
    x.intercept(0x4376ef,init_thread)
    x.intercept(0x436ce1,lambda a: handles())
    x.intercept(0x43b2e4,env,0)
    x.intercept(0x43b2de,module_x,3)
    x.intercept(0x43b2d8,cmd,0)
    x.intercept(0x43b2d2,version_api,0)
    x.intercept(0x42d61b,alloc)
    tests = [b'',b'"',b'""  arg',b' STUNT -r',b'stunt.exe\t-X',
             b'"not closed -x',b'"game.exe"abc',b'\r\n',b'\xffarg',b'STUNT.EXE']
    for i in range(512):
        if i < len(tests):
            raw = tests[i]
        else:
            name = b'"STUNT TRACK DRIVER.EXE"' if i&2 else b'STUNT.EXE'
            whitespace = bytes(rng.choices(b' \v\f\t\n\r',k=i%11))
            arg = bytes(1+rng.randrange(255) for _ in range(i%64))
            raw = name + whitespace + arg
        fail = i in (510,511)
        dll = i&1
        seed = thread if i&4 else 0
        module = 0x480000
        version = rng.getrandbits(32)
        buffer = c.create_string_buffer(raw)
        state = Startup()
        cursor = 0x660000
        log = []
        x.u.mem_write(command,buffer.raw)
        x.put(0x488224,0)
        if fail and not dll:
            # ExitProcess is non-returning. Stop on the actual thunk.
            x.run(0x434034,dll,seed,module,end=0x43b2ea)
            exit_process(x.get(x.u.reg_read(SP)+4))
            expected = 0
        else:
            expected = x.run(0x434034,dll,seed,module)
        retail_log,log = log,[]
        actual = lib.crt_startup(c.byref(state),c.byref(os),dll,seed,module)
        try:
            assert actual==expected and log==retail_log, (i,actual,expected,log,retail_log)
            assert state.library==x.get(0x696308)
            assert (state.thread or 0)==x.get(0x69630c)
            if fail:
                continue
            assert state.environment==x.get(0x48824d)
            assert c.string_at(state.program)==x.text(x.get(0x488220))
            assert c.string_at(state.command)==raw
            assert c.string_at(state.arguments)==x.text(x.get(0x48821c)),(i,raw)
            if dll:
                assert c.string_at(state.module)==x.text(x.get(0x488224))
            else:
                assert not state.module
            assert pack('<BBH',state.version_high,state.version_build,state.version_low)==x.u.mem_read(0x488253,4)
        finally:
            lib.crt_startup_release(c.byref(state))
    x.clear()
    print('512 x86 runtime startup comparisons passed including EXE and DLL thread failures')


def open_tests(x,lib):
    # Keep the retail table check, access/share helpers, console comparison,
    # mode installation, errno store and serial increment inside Unicorn.
    path,handles,modes,thread = 0x670000,0x671000,0x672000,0x673000
    console_hook = 0x674000
    x.u.mem_write(console_hook,b'\xc3')
    rng = Random(0x433d21)
    def open_file(filename,access,share,disposition,attributes):
        nonlocal attempts
        attempts += 1
        log.append(('open',filename,access,share,disposition,attributes))
        return -1 if attempts <= failures else handle
    def create_file(name,access,share,security,disposition,attributes,template):
        assert not security and not template
        return open_file(x.text(name),access,share,disposition,attributes)
    def console(owner,number,end):
        log.append(('console',owner,number,end & 0xffffffff))
    def publish(h):
        log.append(('publish',h))
        return fd
    def terminal(index):
        log.append(('terminal',index))
        return is_terminal
    def last_error():
        log.append('error')
        return -1
    x.intercept(0x43b2f0,create_file,7)
    # Console registration uses cdecl, so the caller cleans the three words.
    def register(value):
        sp = x.u.reg_read(SP)
        console(*(x.get(sp+i) for i in (4,8,12)))
    x.intercept(console_hook,register)
    x.intercept(0x43402a,publish)
    x.intercept(0x436df9,terminal)
    x.intercept(0x4369e2,lambda a:last_error())
    lib.crt_open_shared.argtypes = [c.POINTER(Files),c.c_char_p,uint,uint,uint]
    lib.crt_open_shared.restype = sint
    seen = set()
    dispositions = set()
    for i in range(2048):
        path_bytes = [b'CON',b'con',b'Con',b'con:',b'SAVES\\track1.dat',b''][i%6]
        console_available = bool((i//6)&1)
        flags = (i&7) | (((i//8)&7)<<4) | (((i//64)&7)<<8)
        sharing = rng.choice([0,16,32,48,64,7])
        permission = rng.choice([0,128,256,384])
        mask = rng.choice([0,128,256,384])
        default = rng.choice([0x100,0x200])
        failures = rng.randrange(3)
        is_terminal = rng.randrange(2)
        handle = rng.randint(1,0xffffff)
        serial = rng.getrandbits(32)
        fd = rng.randrange(4)
        table = (uint*4)(10,12,13,14)
        mode_data = (uint*4)(1,2,3,4)
        full = i%25==0
        if not full: table[fd] = 0
        limit = 4 if full or i&1 else 8
        x.u.mem_write(path,path_bytes+b'\0')
        x.u.mem_write(handles,bytes(table))
        x.u.mem_write(modes,bytes(mode_data))
        x.put(0x696320,handles)
        x.put(0x69631c,4)
        x.put(0x69630c,thread)
        x.put(thread+4,0)
        x.put(0x4882cc,modes)
        x.put(0x488278,limit)
        x.put(0x4881d0,console_hook if console_available else 0)
        x.put(0x488171,default)
        x.put(0x488274,mask)
        x.put(0x488270,serial)
        attempts,log = 0,[]
        expected = x.run(0x433d21,0,0,0,0,path,flags,sharing,permission)
        attempts,retail_log,log = 0,log,[]
        api = Open(mask,CreateFile(open_file),LastError(last_error))
        files = Files(api,c.addressof(table),c.addressof(mode_data),4,limit,default,serial,0,
                      Publish(publish),Terminal(terminal),Console(console) if console_available else Console())
        actual = lib.crt_open_shared(c.byref(files),path_bytes,flags,sharing,permission)
        assert actual & 0xffffffff == expected, (i,actual,expected,retail_log,log)
        assert log==retail_log,(i,log,retail_log)
        assert bytes(mode_data)==x.u.mem_read(modes,16),(i,flags,bytes(mode_data),x.u.mem_read(modes,16))
        assert files.error==x.get(thread+4)
        assert files.serial==x.get(0x488270)
        dispositions.update(event[4] for event in log if event[0]=='open')
        seen.add('full' if files.error else 'console' if any(e[0]=='console' for e in log)
                 else ('error' if actual==-1 else ('retry' if attempts==2 else 'first')))
    assert dispositions=={1,2,3,4,5}
    assert seen=={'full','console','error','retry','first'}
    x.clear()
    print('2048 x86 file-open comparisons passed including five dispositions, retry, console and exhaustion')
