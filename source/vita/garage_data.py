"""Export just the English retail editor descriptors and ASP positioning data."""
import hashlib
import struct


def extract_garage(exe_bytes, out):
    if hashlib.sha256(exe_bytes).hexdigest() != 'a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850':
        raise ValueError('Unsupported STUNT.EXE for garage extraction')
    data = memoryview(exe_bytes)[0x2b800:0x75400]
    # Convert the PC pointers into inline Connection records as in garage_init.
    packed = bytearray(b'GAR1')
    packed.extend(data[0x45454:0x4545c])
    for i in range(16):
        start = 0x47848 + 48 * i
        address, = struct.unpack_from('<I', data, start + 44)
        shapes = address - 0x440000
        packed.extend(data[start:start + 44])
        packed.extend(data[shapes:shapes + 4 * 44])
    sheet = (out / 'MENUDATA/PIECES.ASP').read_bytes()
    count, = struct.unpack_from('<I', sheet)
    if count != 64:
        raise ValueError('Unexpected PIECES.ASP frame count')
    for i in range(count):
        offset, = struct.unpack_from('<I', sheet, 4 + 4 * i)
        x, y, width, height = struct.unpack_from('<4i', sheet, offset + 4)
        packed.extend(struct.pack('<4h', x, y, width, height))
    path = 'MENUDATA/GARAGE.BIN'
    with (out / path).open('xb') as output:
        output.write(packed)
    return f'{hashlib.sha256(packed).hexdigest()}  {path}'
