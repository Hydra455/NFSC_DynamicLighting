import re
import struct
import sys
from pathlib import Path

root = Path(__file__).parent.parent
source = (root / "NativeProjectedHeadlights.h").read_text()
exe = Path(sys.argv[1]).read_bytes()
pe = struct.unpack_from("<I", exe, 60)[0]
count = struct.unpack_from("<H", exe, pe + 6)[0]
table = pe + 24 + struct.unpack_from("<H", exe, pe + 20)[0]
sections = [struct.unpack_from("<8sIIII", exe, table + n * 40) for n in range(count)]
_, _, rva, size, offset = next(row for row in sections if row[0].rstrip(b"\0") == b".text")
data = exe[offset:offset+size]
base = struct.unpack_from("<I", exe, pe + 24 + 28)[0] + rva
def values(name):
    return [int(x.strip(), 0) for x in re.search(name+r"\[\]\{([^}]+)\}",source)[1].split(",")]
def match(name):
    hits = list(re.finditer(b"".join(b"." if x<0 else re.escape(bytes([x])) for x in values(name)), data, re.DOTALL))
    assert len(hits)==1,(name,len(hits))
    return hits[0].start()
start=match("pattern")
call=start+17
assert base+call==0x74a541
assert data[call]==0xe8
target=call+5+struct.unpack_from("<i",data,call+1)[0]
assert target==match("query") and base+target==0x7ae710
assert data[start+0xd0:start+0xd0+len(values("clear"))]==bytes(values("clear"))
assert data[start+0xe1:start+0xe9]==bytes.fromhex("c744245c00401cc6")
assert "NativeProjectedHeadlights::Install()" in (root/"Main.cpp").read_text()
assert "NativeTrafficLights::Install()" not in (root/"Main.cpp").read_text()
assert "UpdateNativeHeadlights(" not in (root/"DaylightRenderer.h").read_text()
print("Verified world headlight selection, two-slot clearing and independence from vehicle material flags")
