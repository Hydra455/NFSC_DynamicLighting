import re
import struct
import sys
from pathlib import Path

exe=Path(sys.argv[1]).read_bytes()
root=Path(__file__).parent.parent
pe=struct.unpack_from("<I",exe,60)[0]
count=struct.unpack_from("<H",exe,pe+6)[0]
table=pe+24+struct.unpack_from("<H",exe,pe+20)[0]
sections=[struct.unpack_from("<8sIIII",exe,table+n*40) for n in range(count)]
image=struct.unpack_from("<I",exe,pe+24+28)[0]
def read(va,n):
    rva=va-image
    fo=next(f+rva-v for _,_,v,s,f in sections if v<=rva<v+s)
    return exe[fo:fo+n]
assert image==0x400000
clock=(root/"NativeWorldClock.h").read_text()
signature=bytes(int(x.strip(),0) for x in re.search(r"signature\[\]\{([^}]+)\}",clock)[1].split(","))
assert read(0x6a265a,len(signature))==signature
assert abs(struct.unpack("<f",read(0x9cbc14,4))[0]-1/60)<1e-6
assert struct.unpack_from("<I",signature,2)[0]==0xa62f04
assert struct.unpack_from("<I",signature,16)[0]==0xa62f04
assert "uint32_t Sample()" in clock
assert "if(!ticks){ready=false;return 0;}" in clock
renderer=(root/"DaylightRenderer.h").read_text()
assert "const uint32_t gameTicks=worldClock.Sample();" in renderer
assert "s.gameTimeMultiplier,gameTicks" in renderer
assert "DayLengthMinutes" not in renderer and "DayLengthMinutes" not in (root/"NFSCDynamicLighting.ini").read_text()

light=(root/"NativeStreetLighting.h").read_text()
pattern=[int(x.strip(),0) for x in re.search(r"pattern\[\]\{([^}]+)\}",light)[1].split(",")]
regex=b"".join(b"." if x<0 else re.escape(bytes([x])) for x in pattern)
_,_,va,n,fo=next(row for row in sections if row[0].rstrip(b"\0")==b".text")
matches=list(re.finditer(regex,exe[fo:fo+n],re.DOTALL))
assert len(matches)==1
call=image+va+matches[0].start()+18
assert call==0x746375
target=call+5+struct.unpack("<i",read(call+1,4))[0]
assert target==0x7381a0
for name,offset in [("entry",0),("append",0x205)]:
    data=bytes(int(x.strip(),0) for x in re.search(name+r"\[\]\{([^}]+)\}",light)[1].split(","))
    assert read(target+offset,len(data))==data
assert read(0x7383c1,4)==bytes.fromhex("d95c8a60")
assert read(0x7383cc,6)==bytes.fromhex("8988c8000000")
assert 0x7463ea+5+struct.unpack("<i",read(0x7463eb,4))[0]==target
dynamic=[int(x.strip(),0) for x in re.search(r"dynamicPattern\[\]\{([^}]+)\}",light)[1].split(",")]
matches=list(re.finditer(b"".join(b"." if x<0 else re.escape(bytes([x])) for x in dynamic),exe[fo:fo+n],re.DOTALL))
assert len(matches)==1
assert image+va+matches[0].start()+29==0x7463ea
assert read(0x7bee65,10)==bytes.fromhex("6bc9688db42914140000")
assert read(0x7bee9e,3)==bytes.fromhex("8d4646")
assert read(0x7beeb7,4)==bytes.fromhex("c6460d02")
assert read(0x7beec5,7)==bytes.fromhex("8d4c0903884e0c")
assert read(0x9efd2c,10)==b"HEADLIGHT\0"
assert read(0x9efd20,10)==b"TAILLIGHT\0"
assert read(0xa73298,8)==struct.pack("<II",0x9efd2c,0x9efd20)
assert read(0x9f16d0,6)==b"%s:%s\0"
assert read(0x746e08,7)==bytes.fromhex("d88c94b0000000")
assert "NativeTrafficLights::Install()" not in (root/"Main.cpp").read_text()
assert "UpdateNativeHeadlights(" not in renderer
print("Verified simulation frame accumulator, 60 Hz conversion, and separate static/dynamic light query paths")
