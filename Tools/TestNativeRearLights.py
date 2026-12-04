import re
import struct
import sys
from pathlib import Path

exe = Path(sys.argv[1]).read_bytes()
source = (Path(__file__).parent.parent / 'NativeFlares.h').read_text()
pe = struct.unpack_from('<I', exe, 60)[0]
count = struct.unpack_from('<H', exe, pe + 6)[0]
table = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0]
sections = [struct.unpack_from('<8sIIII', exe, table + n * 40) for n in range(count)]
_, _, rva, size, offset = next(row for row in sections if row[0].rstrip(b'\0') == b'.text')
data = exe[offset:offset+size]
base = struct.unpack_from('<I', exe, pe + 24 + 28)[0] + rva
def read(addr, n): return data[addr-base:addr-base+n]
tokens = re.search(r'const int rearQuery\[\]\{([^}]+)\}', source).group(1).split(',')
pattern = [int(x.strip(), 0) for x in tokens]
hits = list(re.finditer(b''.join(b'.' if x < 0 else re.escape(bytes([x])) for x in pattern), data, re.DOTALL))
assert len(hits) == 1
call = hits[0].start() + 9
assert base + call == 0x746c3c
assert base + call + 5 + struct.unpack_from('<i', data, call+1)[0] == 0x746230
assert read(0x746247, 12) == bytes.fromhex('89 0f 89 4f 60 89 8f c0 00 00 00 89')
assert read(0x746c90, 7) == bytes.fromhex('8b 74 8c 50 d9 46 10')
assert read(0x746cbe, 3) == bytes.fromhex('8b 46 0c')
assert read(0x746d31, 7) == bytes.fromhex('d8 8c 8c b0 00 00 00')
for marker in (0x31a66786, 0xbf700a79, 0xa2a2fc7c, 0x7a5b2f25, 0x7adf7ef8):
    assert b'\x3d' + struct.pack('<I', marker) in read(0x7cc162, 0x4e0)
assert read(0x74d521, 9) == bytes.fromhex('8b 4e 18 d9 46 10 d9 46 14')
print('Verified native rear marker branches, position reads and receiver query layout')
