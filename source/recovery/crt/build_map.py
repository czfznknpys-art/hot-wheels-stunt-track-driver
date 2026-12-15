import csv
from pathlib import Path
here = Path(__file__).resolve().parent
table = {}
def group(file, evidence, rows):
    for item in rows.split():
        key,name = item.split('=')
        addr = '0043'+key
        symbol = 'crt_'+name
        assert symbol+'(' in (here/(file+'.c')).read_text()
        assert addr not in table
        table[addr] = ['recovery/crt/'+file, symbol, evidence]
group('primitives','256 comparisons against original x86 on valid inputs',"""
3bd2=move 4716=heap_extent 4d85=format_flags 4de4=narrow_length 4e08=wide_length
4e2b=hex 4e89=fixed 546e=upper 54b0=fill_bytes 54e7=fill_words 5564=stamp
5572=elapsed 55af=rotate_int 5669=rotate_float 5a19=copy_forward""")
group('primitives','Truncation semantics only, signed fixture, no control word side effects','3b1c=truncate')
group('streams','Single-threaded stream fixture, simulated descriptor services',"""
3ed8=acquire 3f90=recycle 3fc9=dispose 3fe7=terminal 41c0=buffer 42b5=flush
47a0=flush_all 47a5=flush_mask 5553=fflush 5a2f=pushback 3c1f=read_line""")
group('streams','Scanner fixtures plus 512 game string scans against x86, native pointers',"""
38e4=file_get 3900=file_unget 5aca=next 5ad1=return 5e15=spaces 5e54=chars 5ee9=token""")
group('descriptors','Descriptor callback fixtures, single threaded, console branch untested',"""
4237=fd_read 439f=fd_seek 43d9=fd_close 4763=fd_tell 4802=fd_write""")
group('descriptors','2048 x86 comparisons of access, sharing, dispositions, retry, console and mode flags using simulated services','3d21=open_shared')
group('descriptors','512 x86 startup comparisons of executable, arguments, version and thread failure using simulated services','4034=startup')
group('descriptors','Simulated heap expansion failure, rollback, copy and release','39b4=resize')
group('descriptors','Byte count fixture plus 1056 formatted output comparisons against x86','3a2e=store_char')
group('descriptors','Callback order and exit code fixture, no OS termination','38a7=normal_exit 38bf=quick_exit 41a1=exit_process')
group('arena','3000 x86 comparisons of arena bytes and returned offsets on mixed requests','444e=arena_take 44f6=arena_release')
group('arena','Three x86 comparisons of address-ordered arena insertion','4601=arena_link')
group('arena','Arena growth fixtures with simulated reservation and preparation callbacks','4675=grow 4705=prepare_grow')
group('format','512 x86 scans across both game format addresses including stream state and EOF, number and set callbacks external','3908=vscan 3945=scan 5ad9=scan_dispatch 5d20=input_spec')
group('format','1056 x86 format comparisons over 33 game literals and 128 wide string cases, native arguments','3a41=format 48a8=vformat 4c47=output_spec 4f85=render')
group('format','Host decimal formatting compared against x86 for 32 field-pair outputs using the game float format','4f7e=float_text')
group('services','4096-byte temp file round trip with bounded load and explicit buffer','3858=save_page 3870=load_page')
group('services','Simulated runtime hooks and thread storage, no Windows startup','3b54=entry 4018=thread_field 4024=thread 415b=init_process')
group('services','Descriptor service fixtures, caller provides OS hooks','3b3a=change_dir 3cfd=open_default 47e0=get_echo 5488=report')
group('services','Buffer mode fixtures with and without a supplied buffer','3c9a=setbuf')
group('services','Host getpid substitution checked against process ID','42ab=process_id')
group('services','Retail heap failure callback returns zero, fixture checked','4760=retry_allocation')
group('services','256 x86 comparisons of initialized control, status and tags, preserved upper word and returned EAX','5589=single_precision')
with (here/'map.tsv').open('w') as f:
    out=csv.writer(f,delimiter='\t',lineterminator='\n')
    out.writerow(('address','listing_name','module','routine','evidence'))
    for row in csv.DictReader((here/'../../coverage.tsv').open(),delimiter='\t'):
        addr = row['address']
        if addr in table: out.writerow([addr,row['listing_name'],*table.pop(addr)])
    assert not table
