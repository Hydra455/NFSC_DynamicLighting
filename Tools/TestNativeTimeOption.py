import re
import struct
import sys
from pathlib import Path

exe = Path(sys.argv[1]).read_bytes()
source = (Path(__file__).parent.parent / "NativeTimeOption.h").read_text()
pe = struct.unpack_from("<I", exe, 60)[0]
count = struct.unpack_from("<H", exe, pe + 6)[0]
table = pe + 24 + struct.unpack_from("<H", exe, pe + 20)[0]
sections = [struct.unpack_from("<8sIIII", exe, table + n * 40) for n in range(count)]
image = struct.unpack_from("<I", exe, pe + 24 + 28)[0]
assert image == 0x400000

def read(va, length):
    rva = va - image
    offset = next(fo + rva - v for _, _, v, size, fo in sections if v <= rva < v + size)
    return exe[offset:offset + length]

checks = re.findall(r'check\((0x[0-9a-f]+),\{([^}]+)\}\)', source)
assert len(checks) == 8
for address, fields in checks:
    data = bytes(int(x.strip(), 0) for x in fields.split(","))
    assert read(int(address, 0), len(data)) == data
expected = [int(x, 0) for x in re.search(r'expected\[\]\{([^}]+)\}',source)[1].split(",")]
assert len(expected) == 15
assert struct.unpack("<15I", read(0x9d1c24, 60)) == tuple(expected)
for site, option in [(0x5c6921, 0x13db), (0x5c6a31, 0x13d9)]:
    data = read(site, 18)
    assert data[0] == 0x68 and struct.unpack_from("<I", data, 1)[0] == option
    assert data[5:8] == b"\x8b\xce\xe8"
    assert site + 12 + struct.unpack_from("<i",data,8)[0] == 0x5c1d70
    assert data[12:] == b"\x8b\x06\x8b\xce\xff\x50"
assert read(0x9d54e8,10) == b"OPTION_%d\0"
assert read(0x58bfba,3) == b"\xc2\x14\x00"
assert read(0x58c031,3) == b"\xc2\x08\x00"
assert read(0x5bcad7,3) == b"\xc2\x08\x00"
assert read(0x5c2180,3) == b"\xc2\x04\x00"
print("Verified both native graphics-menu call sites, widget vtable, constructor, text and navigation signatures")
