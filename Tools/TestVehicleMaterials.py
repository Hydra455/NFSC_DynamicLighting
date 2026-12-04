"""Verify native car environment-map RGB controls in the actual game resources."""
import struct
import re
import sys
from pathlib import Path

b=Path(sys.argv[1]).read_bytes()
pe=struct.unpack_from('<I',b,60)[0];n=struct.unpack_from('<H',b,pe+6)[0]
off=pe+24+struct.unpack_from('<H',b,pe+20)[0]
sections=[struct.unpack_from('<8s4I',b,off+40*i) for i in range(n)]
def fileoff(rva):return next(f+rva-a for _,v,a,s,f in sections if a<=rva<a+s)
base=fileoff(struct.unpack_from('<I',b,pe+24+96+16)[0])
resources={}
def walk(o,path):
    d=base+o;nn,ni=struct.unpack_from('<HH',b,d+12)
    for i in range(nn+ni):
        k,v=struct.unpack_from('<II',b,d+16+8*i)
        if k>>31:
            q=base+(k&0x7fffffff);l=struct.unpack_from('<H',b,q)[0];key=b[q+2:q+2+2*l].decode('utf-16le')
        else:key=k
        if v>>31:walk(v&0x7fffffff,path+[key])
        elif len(path)==2 and path[0]==10:
            r,s=struct.unpack_from('<II',b,base+v);f=fileoff(r);resources[path[1]]=b[f:f+s]
walk(0,[])
checked=0
for name in ('IDI_CAR_FX','IDI_CARNORMALMAP_FX'):
    data=resources[name];w=struct.unpack_from('<%dI'%(len(data)//4),data)
    for i in range(len(w)-8):
        if w[i] not in (0xfffe0200,0xfffe0300) or w[i+2]!=0x42415443 or w[i+1]&0xffff!=0xfffe:continue
        j=i+1
        while w[j]&65535==65534:j+=1+((w[j]>>16)&32767)
        t=data[(i+3)*4:j*4];count,offset=struct.unpack_from('<II',t,12)
        regs={};harmonic=False
        for k in range(count):
            a,rs,reg,rc,_,ty,df=struct.unpack_from('<IHHHHII',t,offset+k*20)
            if rs==2:regs[t[a:].split(b'\0',1)[0].decode('ascii')]=reg
            if t[a:].split(b'\0',1)[0]==b'cavHarmonicCoeff':
                harmonic=(rs,reg,rc)==(2,0,10) and struct.unpack_from('<6H',t,ty)==(1,3,1,4,10,0)
        if not {'cvEnvmapMin','cvEnvmapRange'}<=regs.keys():continue
        mn,rg=regs['cvEnvmapMin'],regs['cvEnvmapRange'];instructions=[]
        while w[j]!=65535:
            n=(w[j]>>24)&15;instructions.append((w[j]&65535,w[j+1:j+n+1]));j+=n+1
        # Native shader builds COLOR1.rgb from a scaled range plus minimum.
        assert any(op==1 and len(v)==2 and (v[0]>>16)&15==7 and v[1]==0xa0e40000|rg for op,v in instructions)
        assert any(op==4 and len(v)==4 and (v[0]>>16)&15==7 and v[-1]==0xa0e40000|mn for op,v in instructions)
        assert harmonic and any(op==4 and len(v)==4 and (v[0]>>16)&15==7 and v[-1]==0xa0e40000 for op,v in instructions)
        checked+=1
assert checked==5,checked
print('Verified independent environment-map minimum/range RGB in five native car vertex programs')
print('Verified constant ambient term c0 in all five native car vertex programs')
_,_,_,size,offset=next(s for s in sections if s[0].startswith(b'.text'))
code=b[offset:offset+size]
getter=list(re.finditer(rb'\x8b\x0d....\x33\xc0\x83\xf9\x06\x0f\x94\xc0\xc3',code,re.S))
enter=list(re.finditer(rb'\x83\xc4\x04\x85\xc0\xc7\x05....\x06\x00\x00\x00\x74\x1b\x8d\x49\x00',code,re.S))
assert len(getter)==len(enter)==1
assert getter[0].group()[2:6]==enter[0].group()[7:11]
address=struct.unpack_from('<I',getter[0].group(),2)[0]
imagebase=struct.unpack_from('<I',b,pe+24+28)[0]
assert any(s.startswith(b'.data') and a<=address-imagebase<a+v-3 for s,v,a,_,_ in sections)
assert b'\xc7\x05'+getter[0].group()[2:6]+b'\x03\x00\x00\x00' in code
print('Verified separate native gameplay and FE state transitions')
