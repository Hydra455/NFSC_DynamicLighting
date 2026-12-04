import re
import struct
import sys
from pathlib import Path

exe = Path(sys.argv[1]).read_bytes()
source = (Path(__file__).parent.parent / 'NativeSceneryShadows.h').read_text()
pe = struct.unpack_from('<I', exe, 60)[0]
count = struct.unpack_from('<H', exe, pe+6)[0]
table = pe+24+struct.unpack_from('<H', exe, pe+20)[0]
sections = [struct.unpack_from('<8sIIII',exe,table+n*40) for n in range(count)]
_, _, rva, size, offset = next(row for row in sections if row[0].rstrip(b'\0')==b'.text')
data = exe[offset:offset+size]

def match(name):
    p = [int(x.strip(),0) for x in re.search(r'const int '+name+r'\[\]\{([^}]+)\}',source).group(1).split(',')]
    hits = list(re.finditer(b''.join(b'.' if x<0 else re.escape(bytes([x])) for x in p),data,re.DOTALL))
    assert len(hits)==1,(name,len(hits))
    return hits[0].start()

loader,reader,active = (match(n) for n in ('loader','reader','active'))
ptr, count = [struct.unpack_from('<I',data,loader+i)[0] for i in (14,31)]
assert ptr==struct.unpack_from('<I',data,reader+6)[0] and count==ptr+4
assert active+9+struct.unpack_from('<i',data,active+5)[0]==reader
assert data[active+16:active+21]==bytes.fromhex('8a 40 04 24 18')
print('Verified scenery override loader, six-byte lookup and native inactive mask')
