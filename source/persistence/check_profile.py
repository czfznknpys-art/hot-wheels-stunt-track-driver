"""Check the portable save and editor file formats in isolated temporary storage."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import shutil
import struct
import subprocess
import sys

source = Path(__file__).resolve().parents[1]
data = Path(sys.argv[1])
driver = r'''
#include <assert.h>
#include "portable/engine/app.h"
#include "portable/bytes.h"
const char *root_path;
int main(int argc, char **argv) {
    assert(argc == 2);
    root_path = argv[1];
    App game = {0};
    assert(profile_load(&game));
    for (int slot = 0; slot < 4; ++slot) {
        game.slot = slot;
        assert(editor_open(&game) && game.garage.count == 1);
        assert(editor_input(&game, UI_OK) == 0 && game.garage.count == 2);
        assert(editor_input(&game, UI_SQUARE) == 0 && game.garage.count == 1);
    }
    uint8_t bytes[8] = {0};
    stunt_write16(bytes + 1, UINT16_C(0x8000));
    stunt_write32(bytes + 3, UINT32_C(0x80000000));
    assert(stunt_read_i16(bytes + 1) == INT16_MIN);
    assert(stunt_read_i32(bytes + 3) == INT32_MIN);
    assert(bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 128 && bytes[3] == 0 &&
           bytes[4] == 0 && bytes[5] == 0 && bytes[6] == 128 && bytes[7] == 0);
    assert(profile_save(&game) && !game.save_error);
    return 0;
}
'''

def snapshot(generation, records):
    head = b'STP1' + struct.pack('<I', generation) + records
    assert len(head) == 756
    value = 2166136261
    for byte in head:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return head + struct.pack('<I', value)

with TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    saves = tmp/'SAVES'
    saves.mkdir()
    menu = tmp/'MENUDATA'
    menu.mkdir()
    for name in ('GARAGE.BIN', 'GARAGE.MAP'):
        shutil.copyfile(data/'MENUDATA'/name, menu/name)
    original = b''
    for name in ('TIMES.DAT', 'ONOFF.DAT', 'WHEEL.DAT'):
        original += (data/'SAVES'/name).read_bytes()
        shutil.copyfile(data/'SAVES'/name, saves/name)
    for slot in range(4):
        name = f'TRACK{slot}.DAT'
        shutil.copyfile(data/'SAVES'/name, saves/name)
    probe = tmp/'test'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-pedantic', '-ffunction-sections', '-fdata-sections',
                    '-Wl,--gc-sections', '-I.', '-x', 'c', '-', 'portable/engine/editor.c',
                    'portable/engine/profile.c', 'assets/assets.c', 'garage/garage.c',
                    'tracks/compile.c', 'times.c', '-o', probe], cwd=source, text=True,
                   input=driver, check=True)
    def save():
        subprocess.run([probe, tmp], check=True)
    first, second = saves/'PROFILE0.VIT', saves/'PROFILE1.VIT'
    save()
    assert first.read_bytes() == snapshot(1, original)
    save()
    assert second.read_bytes() == snapshot(2, original)
    changed = struct.pack('<I', 0x80000001) + original[4:480] + struct.pack('<I', 0xff00ee11) + original[484:]
    first.write_bytes(snapshot(0xffffffff, changed))
    second.write_bytes(snapshot(0xfffffffe, original))
    save()
    assert second.read_bytes() == snapshot(0, changed)
    save()
    assert first.read_bytes() == snapshot(1, changed)
    for damaged in (snapshot(2, original)[:-1], snapshot(2, original) + b'x',
                    snapshot(2, original)[:756] + b'bad!', snapshot(2, original[:508] + bytes(240))):
        second.write_bytes(damaged)
        save()
        assert second.read_bytes() == snapshot(2, changed)
    assert all(p.read_bytes() == (data/'SAVES'/p.name).read_bytes() for p in saves.glob('*.DAT'))
print('STP1, four GAR1 editor slots, generation wrap and four damaged slot recoveries passed')
