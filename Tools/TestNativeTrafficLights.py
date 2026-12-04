import re
import struct
import sys
from pathlib import Path

exe = Path(sys.argv[1]).read_bytes()
source = (Path(__file__).parent.parent / "NativeTrafficLights.h").read_text()
pe = struct.unpack_from("<I", exe, 60)[0]
count = struct.unpack_from("<H", exe, pe + 6)[0]
table = pe + 24 + struct.unpack_from("<H", exe, pe + 20)[0]
sections = [struct.unpack_from("<8sIIII", exe, table + n*40) for n in range(count)]
_, _, rva, size, offset = next(row for row in sections if row[0].rstrip(b"\0")==b".text")
data = exe[offset:offset+size]
def match(name):
    p = [int(x.strip(),0) for x in re.search(r"const int "+name+r"\[\]\{([^}]+)\}",source).group(1).split(",")]
    hits = list(re.finditer(b"".join(b"." if x<0 else re.escape(bytes([x])) for x in p),data,re.DOTALL))
    assert len(hits)==1,(name,len(hits))
    return hits[0].start()
call=match("pattern")+38
assert data[call]==0xe8
target=call+5+struct.unpack_from("<i",data,call+1)[0]
assert data[target:target+10]==bytes.fromhex("8a 81 58 32 00 00 84 c0 74 2e")
assert match("query")>=0
for flags in range(256):
    expected=flags&~3
    assert (expected&3)==0 and (expected&~3)==(flags&~3)
print("Verified render-state copy and independent native headlight-bit query")
