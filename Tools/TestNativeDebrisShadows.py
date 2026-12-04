import re,struct,sys
from pathlib import Path
exe=Path(sys.argv[1]).read_bytes()
source=(Path(__file__).parent.parent/'NativeDebrisShadows.h').read_text()
pe=struct.unpack_from('<I',exe,60)[0];n=struct.unpack_from('<H',exe,pe+6)[0]
table=pe+24+struct.unpack_from('<H',exe,pe+20)[0]
sections=[struct.unpack_from('<8sIIII',exe,table+i*40) for i in range(n)]
_,_,rva,size,offset=next(x for x in sections if x[0].rstrip(b'\0')==b'.text');data=exe[offset:offset+size]
def match(name,head=None):
    p=[int(x,0) for x in re.search(r'int '+name+r'\[\]\{([^}]+)',source).group(1).split(',')]
    if head is not None:p[1:5]=p[24:28]=list(struct.pack('<I',head))
    hits=list(re.finditer(b''.join(b'.' if x<0 else re.escape(bytes([x])) for x in p),data,re.S));assert len(hits)==1,(name,len(hits))
    return hits[0].start()
ctor=match('ctor');head=struct.unpack_from('<I',data,ctor+68)[0];tail=struct.unpack_from('<I',data,ctor+49)[0]
assert head+4==tail==struct.unpack_from('<I',data,ctor+59)[0]
iterator=match('iter',head);pose=match('pose');update=iterator+44+struct.unpack_from('<i',data,iterator+40)[0]
assert 0<pose-update<0x300
setter=pose+22+struct.unpack_from('<i',data,pose+18)[0]
assert data[setter:setter+8]==bytes.fromhex('8b 44 24 04 85 c0 74 41')
assert bytes.fromhex('8d 46 60 50') in data[setter:setter+80] and bytes.fromhex('83 c1 40 51') in data[setter:setter+80]
assert bytes.fromhex('8b 56 18 6a 00 6a 01 6a 00 52 8b c8 e8') in data[update:pose]
print('Verified smackable connector list, simple model constructor and final native pose copy')
