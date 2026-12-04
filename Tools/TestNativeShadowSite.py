import re
import struct
import sys
from pathlib import Path

exe = Path(sys.argv[1]).read_bytes()
source = (Path(__file__).parent.parent / "NativeSunShadows.h").read_text()
pe = struct.unpack_from("<I", exe, 60)[0]
count = struct.unpack_from("<H", exe, pe + 6)[0]
table = pe + 24 + struct.unpack_from("<H", exe, pe + 20)[0]
sections = [struct.unpack_from("<8sIIII", exe, table + n*40) for n in range(count)]
_, _, rva, size, offset = next(row for row in sections if row[0].rstrip(b"\0") == b".text")
data = exe[offset:offset+size]
pattern = [int(x.strip(),0) for x in re.search(r"const int pattern\[\]\{([^}]+)\}",source).group(1).split(",")]
regex = b"".join(b"." if x<0 else re.escape(bytes([x])) for x in pattern)
hits = list(re.finditer(regex,data,re.DOTALL))
assert len(hits)==1
call = hits[0].start()+71
def resolve(pos):
    return pos+5+struct.unpack_from("<i",data,pos+1)[0]
assert data[call]==0xE8
target=resolve(call)
assert data[target]==0xE9
wrapper=resolve(target)
assert data[wrapper:wrapper+16]==bytes.fromhex("8b 44 24 08 8b 4c 24 0c 8b 54 24 04 50 51 52 e8")
assert data[wrapper+20]==0xC3
thunk=resolve(wrapper+15)
assert data[thunk:thunk+2]==b"\xff\x25"
slot=struct.unpack_from("<I",data,thunk+2)[0]
image=struct.unpack_from("<I",exe,pe+24+28)[0]
import_rva=struct.unpack_from("<I",exe,pe+24+96+8)[0]
def fileoff(r):
    return next(fo+r-va for _,vs,va,fs,fo in sections if va<=r<va+fs)
entry=fileoff(import_rva)
found=False
while struct.unpack_from("<I",exe,entry+12)[0]:
    orig,_,_,name,first=struct.unpack_from("<5I",exe,entry)
    dll=exe[fileoff(name):].split(b"\0",1)[0].lower()
    if dll==b"d3dx9_30.dll" and first<=slot-image and (slot-image-first)%4==0:
        j=(slot-image-first)//4
        if j<4096:
            p=fileoff(orig or first)
            for k in range(j+1):
                val=struct.unpack_from("<I",exe,p+k*4)[0]
                if not val:break
                if k==j and not val&0x80000000:
                    found=exe[fileoff(val)+2:].split(b"\0",1)[0]==b"D3DXVec3Transform"
                    if found:break
    entry+=20
    if found:break
assert found
print("Verified unique native ambient shadow call site and D3DXVec3Transform import")
