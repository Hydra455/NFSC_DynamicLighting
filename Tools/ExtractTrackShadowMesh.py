"""Extract bounded static caster meshes from Carbon's own scenery/solid records."""
import argparse
import collections
import math
import mmap
import struct
from pathlib import Path
import numpy as np

def chunks(data,start,end):
    p=start
    result=[]
    while p+8<=end:
        k,s=struct.unpack_from('<II',data,p)
        if s>end-p-8:return []
        result.append((k,p+8,s));p+=8+s
    return result if p==end else []

def containers(data,kind):
    marker=struct.pack('<I',kind);p=0
    while (p:=data.find(marker,p))>=0:
        size=struct.unpack_from('<I',data,p+4)[0] if p+8<=len(data) else 0
        if 8<=size<=32*1024*1024 and p+8+size<=len(data):
            c=chunks(data,p+8,p+8+size)
            if c:yield c
        p+=4

def span(a,s):
    pad=(-a)%16
    return a+pad,s-pad

def caster_name(name):
    n=name.lower()
    if n.startswith(('sky','pan_','rfl_','lit_','neon','sing_')):return False
    if any(w in n for w in ('water','fountainwtr','flare','lightbeam','floodbeam','reflection','roadmark','minivan','trafficcar','airliner','trainSky'.lower(),'grass','billboardglow','trackbarrier','blocking','lightblocker','bulletblocker')):return False
    if n.startswith(('xbu_','xbs_','xb_','xws_','xwu_','xw_','xlw_','xtu_','xt_','sk ytrain_'.replace(' ',''),'stairs','lowstairs','cust_')):return True
    if n.startswith(('xss_','xsu_','xs_')):return True
    # All solid prop families, rather than a list of individual object names.
    if n.startswith(('xou_','xos_','xo_','xol_','xoa_','xba_','cus_','object','unq_','skytrain_')):return True
    return any(w in n for w in ('building','bld','bridge','overpass','wall','roof','tower','stairs','tunnel','monorail',' viaduct'.strip()))

def detail_prop(name):
    return name.lower().startswith(('xss_','xsu_','xs_','xou_','xos_','xo_','xtu_','xt_'))

def tree_prop(name):
    n=name.lower()
    return n.startswith(('xtu_','xt_')) or (n.startswith(('xos_','xou_','xo_')) and 'smacktree' in n)

def placements(data,rows=None,w2c=False):
    seen=set()
    for parts in containers(data,0x80034100):
        c={k:(a,s) for k,a,s in parts}
        if not all(k in c for k in (0x34101,0x34102,0x34103)):continue
        h,hs=c[0x34101];a,il=c[0x34102];v,vl=span(*c[0x34103])
        if hs<16 or not il or il%72 or vl<0 or vl%96:continue
        section=struct.unpack_from('<I',data,h+12)[0]
        owners={}
        if rows is not None and 0x34106 in c:
            oa,os=c[0x34106]
            if os%4==0:
                for owner,ordinal in struct.iter_unpack('<HH',data[oa:oa+os]):
                    if owner>=len(rows):continue
                    expected_section,expected_ordinal,_=rows[owner]
                    if w2c:
                        # W2C stores zero in the stream-side ordinal field. The
                        # matching main-track table supplies the real placement ordinal.
                        if expected_section==section and expected_ordinal<vl//96 and ordinal in (0,expected_ordinal):
                            owners[expected_ordinal]=owner
                    elif (expected_section,expected_ordinal)==(section,ordinal):owners[ordinal]=owner
        for i in range(v,v+vl,96):
            # +28 is a per-instance auxiliary index, not the scenery model.
            # +84 is the model table index (identical for repeated instances).
            index=struct.unpack_from('<H',data,i+84)[0]
            if index>=il//72:continue
            info=a+index*72
            name=data[info:info+24].split(b'\0')[0].decode('ascii','replace')
            if not caster_name(name):continue
            keys=struct.unpack_from('<4I',data,info+24)
            lo=np.array(struct.unpack_from('<3f',data,i),dtype=np.float32)
            hi=np.array(struct.unpack_from('<3f',data,i+16),dtype=np.float32)
            pos=np.array(struct.unpack_from('<3f',data,i+32),dtype=np.float32)
            rot=np.array(struct.unpack_from('<9f',data,i+44),dtype=np.float32).reshape(3,3)
            if not np.isfinite(np.concatenate((lo,hi,pos,rot.ravel()))).all() or np.any(lo>hi) or np.any(abs(lo)>30000) or np.any(abs(hi)>30000):continue
            size=hi-lo
            if size[2]<(.22 if detail_prop(name) else .45) or max(size)>600 or max(size)<(.35 if detail_prop(name) else .8) or np.max(abs(rot))>5:continue
            ident=(keys,tuple(np.round(pos,3)),tuple(np.round(rot.ravel(),4)),tuple(np.round(lo,2)))
            if ident in seen:continue
            seen.add(ident)
            item=(section,name,keys,lo,hi,pos,rot)
            yield item if rows is None else (*item,owners.get((i-v)//96,65535))

def override_rows(path):
    raw=path.read_bytes();matches=[]
    marker=struct.pack('<I',0x34108)
    for parts in containers(raw,0x80034100):
        matches.extend((a,s) for k,a,s in parts if k==0x34108)
    # L5RA stores the table as a top-level chunk, not a scenery section.
    if not matches:
        p=0
        while (p:=raw.find(marker,p))>=0:
            s=struct.unpack_from('<I',raw,p+4)[0] if p+8<=len(raw) else 0
            if 6<=s<=65534*6+5 and p+8+s<=len(raw) and s%6 in (0,2):
                r=list(struct.iter_unpack('<HHH',raw[p+8:p+8+s//6*6]));
                if len({x[:2] for x in r})==len(r) and len(r)>1000:matches.append((p+8,s))
            p+=4
    if len(matches)!=1:raise ValueError('unrecognized scenery override table')
    a,s=matches[0];return list(struct.iter_unpack('<HHH',raw[a:a+s//6*6]))

def alpha_image(payload,w,h,fmt):
    bw=(w+3)//4;bh=(h+3)//4;block=8 if fmt==b'DXT1' else 16
    raw=np.frombuffer(payload,dtype=np.uint8).reshape(bh,bw,block)
    if fmt==b'DXT1':
        c0=raw[:,:,0].astype(np.uint16)|(raw[:,:,1].astype(np.uint16)<<8)
        c1=raw[:,:,2].astype(np.uint16)|(raw[:,:,3].astype(np.uint16)<<8)
        value=np.zeros((bh,bw,16),dtype=np.uint8)
        for i in range(16):value[:,:,i]=np.where((c0<=c1)&(((raw[:,:,4+i//4]>>(2*(i%4)))&3)==3),0,255)
    elif fmt==b'DXT3':
        value=np.stack([((raw[:,:,i//2]>>(4*(i%2)))&15)*17 for i in range(16)],axis=2)
    else:
        a=raw[:,:,0].astype(np.int32);b=raw[:,:,1].astype(np.int32)
        table=[a,b]+[np.where(a>b,((7-i)*a+i*b)//7,((5-i)*a+i*b)//5) for i in range(1,5)]
        table.extend([np.where(a>b,(2*a+5*b)//7,0),np.where(a>b,(a+6*b)//7,255)])
        table=np.stack(table,axis=2).astype(np.uint8)
        bits=np.zeros((bh,bw),dtype=np.uint64)
        for i in range(6):bits|=raw[:,:,i+2].astype(np.uint64)<<(8*i)
        value=np.take_along_axis(table,np.stack([((bits>>(3*i))&7).astype(np.intp) for i in range(16)],axis=2),axis=2)
    return value.reshape(bh,bw,4,4).transpose(0,2,1,3).reshape(bh*4,bw*4)[:h,:w]

def texture_names(data):
    result={};alpha={}
    for parts in containers(data,0xb3310000):
        c={k:(a,s) for k,a,s in parts}
        if 0x33310002 not in c or 0x33310004 not in c:continue
        ks,kl=c[0x33310002];h,hl=c[0x33310004];h+=12
        for j in range(kl//8):
            if h+77>c[0x33310004][0]+hl:break
            key=struct.unpack_from('<I',data,ks+j*8)[0]
            if struct.unpack_from('<I',data,h)[0]!=key:break
            ln=data[h+76]
            name=data[h+77:h+77+ln].split(b'\0')[0].decode('ascii','replace').lower()
            result[key]=name
            if key not in alpha and (name.startswith('org_') or 'chainlink' in name):
                fs,fl=c.get(0x33310005,(0,0))
                if fl==kl//8*24:
                    fmt=data[fs+j*24+12:fs+j*24+16]
                    w,ht=struct.unpack_from('<HH',data,h+28);offset,size=struct.unpack_from('<IxxxxI',data,h+8)
                    top=struct.unpack_from('<I',data,h+24)[0]
                    end=max(a+s for _,a,s in parts)
                    dp=data.find(b'\x00\x002\xb3',end,min(end+256,len(data)))
                    if fmt in (b'DXT1',b'DXT3',b'DXT5') and 4<=w<=1024 and 4<=ht<=1024 and dp>=0:
                        de=dp+8+struct.unpack_from('<I',data,dp+4)[0]
                        if de<=len(data):
                            payload=next(((a,s) for k,a,s in chunks(data,dp+8,de) if k==0x33320002),None)
                            length=((w+3)//4)*((ht+3)//4)*(8 if fmt==b'DXT1' else 16)
                            if payload and length==top and length<=size:
                                a,s=payload;ds=(a+127)&~127
                                if ds+offset+length<=a+s:
                                    image=alpha_image(data[ds+offset:ds+offset+length],w,ht,fmt)
                                    if image.min()<128 and image.max()>=128:alpha[key]=image
            h+=89+ln
    return result,alpha

def cutout(tri,uv,image):
    # Subdivide each textured triangle; keep only samples covered by original
    # alpha. This produces a coarse geometric silhouette without runtime textures.
    n=4;weights=[]
    def bary(x,y):return (1-(x+y)/n,x/n,y/n)
    for i in range(n):
        for j in range(n-i):
            weights.append([bary(i,j),bary(i+1,j),bary(i,j+1)])
            if i+j<n-1:weights.append([bary(i+1,j),bary(i+1,j+1),bary(i,j+1)])
    w=np.array(weights,dtype=np.float32)
    sample=np.einsum('sv, tvd->tsd',w.mean(axis=1),uv)
    h,width=image.shape
    x=np.floor(np.mod(sample[:,:,0],1)*width).astype(np.intp)%width
    y=np.floor(np.mod(sample[:,:,1],1)*h).astype(np.intp)%h
    keep=image[y,x]>=128
    return np.einsum('suv,tvd->tsud',w,tri)[keep]

def solid_mesh(data,parts,texnames,alpha,tree):
    c={k:(a,s) for k,a,s in parts}
    if not all(k in c for k in (0x134011,0x80134100,0x134012)):return None
    h,hs=span(*c[0x134011])
    if hs<144:return None
    lo=np.array(struct.unpack_from('<3f',data,h+32));hi=np.array(struct.unpack_from('<3f',data,h+48))
    if not np.isfinite(np.r_[lo,hi]).all() or np.any(lo>hi):return None
    ta,ts=c[0x134012]
    if ts%8:return None
    keys=[key for key,unused in struct.iter_unpack('<II',data[ta:ta+ts])]
    a,s=c[0x80134100];geo=chunks(data,a,a+s)
    if not geo:return None
    g={k:(a,s) for k,a,s in geo}
    if not all(k in g for k in (0x134b02,0x134b03,0x134b01)):return None
    ma,ms=span(*g[0x134b02]);ia,isz=span(*g[0x134b03])
    if ms<=0 or ms%144 or isz<6 or isz%2:return None
    mats=list(struct.iter_unpack('<36I',data[ma:ma+ms]))
    streams=[span(a,s) for k,a,s in geo if k==0x134b01]
    if not streams or len(mats)>128:return None
    # Carbon records have vertex count at +64, triangle count at +96,
    # index count at +124. Streams group consecutive materials.
    def partition(si,mi):
        if si==len(streams):return [] if mi==len(mats) else None
        start,length=streams[si];total=0
        for j in range(mi,len(mats)):
            total+=mats[j][16]
            if not total or length%total:continue
            stride=length//total
            if stride not in (24,28,32,36,40,44,48,52,56,60,64,68,72,76,80):continue
            tail=partition(si+1,j+1)
            if tail is not None:
                layout=[];p=start;base=0
                for m in mats[mi:j+1]:
                    layout.append((p,stride,base));p+=m[16]*stride;base+=m[16]
                return layout+tail
        return None
    layout=partition(0,0)
    if layout is None:return None
    count=sum(m[31] for m in mats)
    # Native index chunks are padded to four-byte alignment, including odd-count meshes.
    if isz!=count*2 and not (count%2 and isz==count*2+2 and data[ia+count*2:ia+isz]==b'\0\0'):return None
    index=np.frombuffer(data,dtype='<u2',count=count,offset=ia)
    all_tri=[];cursor=0
    for m,(v,stride,base) in zip(mats,layout):
        n=m[16];ic=m[31];ix=index[cursor:cursor+ic].astype(np.int32);cursor+=ic
        if n<3 or ic<3 or ic%3 or m[24]*3!=ic:continue
        if ix.min()>=base and ix.max()<base+n:ix-=base
        elif ix.max()>=n:continue
        texture=keys[m[7]&255] if (m[7]&255)<len(keys) else 0
        name=texnames.get(texture,'');mask=alpha.get(texture)
        if tree and mask is None and not any(w in name for w in ('bark','trunk','treewood','woodtrunk','palmbase')):continue
        if any(w in name for w in ('glass','decal','flare','glow','water','grass','neon')):continue
        if mask is None and any(w in name for w in ('leaf','leaves','foliage','frond','hedge','chainlink')):continue
        verts=np.ndarray((n,3),dtype='<f4',buffer=data,offset=v,strides=(stride,4))
        if not np.isfinite(verts).all() or np.any(verts<lo-.25) or np.any(verts>hi+.25):continue
        tri=verts[ix].reshape(-1,3,3).copy()
        if mask is not None:
            if stride!=36:continue
            uv=np.ndarray((n,2),dtype='<f4',buffer=data,offset=v+28,strides=(stride,4))[ix].reshape(-1,3,2)
            if not np.isfinite(uv).all() or np.any(abs(uv)>64):continue
            tri=cutout(tri,uv,mask)
            if not len(tri):continue
        all_tri.append(tri)
    return np.concatenate(all_tri) if all_tri else None

def simplify(tri,limit):
    if len(tri)<=limit:return tri
    # Cluster nearby vertices within the mesh, preserving actual geometry and
    # removing collapsed or duplicate triangles. Never substitute a box.
    lo=tri.min(axis=(0,1));hi=tri.max(axis=(0,1));size=max(hi-lo)
    for scale in (64,48,32,24,16,12,8,6,4):
        q=np.rint((tri-lo)/(max(size,.01)/scale)).astype(np.int32)
        _,first,ids=np.unique(q.reshape(-1,3),axis=0,return_index=True,return_inverse=True)
        ids=ids.reshape(-1,3);valid=(ids[:,0]!=ids[:,1])&(ids[:,1]!=ids[:,2])&(ids[:,0]!=ids[:,2])
        if not valid.any():break
        indexes=np.flatnonzero(valid);_,unique=np.unique(np.sort(ids[valid],axis=1),axis=0,return_index=True)
        reduced=tri.reshape(-1,3)[first[ids[indexes[np.sort(unique)]]]]
        if len(reduced)<=limit:return reduced
    return tri

def extract(stream,out,track,w2c=False):
    rows=override_rows(track) if track else []
    with stream.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        if w2c:audit_w2c_owners(data,rows)
        plants=list(placements(data,rows,w2c))
        wanted={}
        for section,name,keys,*_ in plants:
            for key in keys:
                if key:wanted[key]=wanted.get(key,False) or tree_prop(name)
        names,alpha=texture_names(data);meshes={}
        print('placements',len(plants),'wanted solids',len(wanted),'texture names',len(names),'cutout masks',len(alpha),flush=True)
        for parts in containers(data,0x80134010):
            if not parts or parts[0][0]!=0x134011:continue
            h,s=span(parts[0][1],parts[0][2])
            if s<144:continue
            key=struct.unpack_from('<I',data,h+16)[0]
            if key not in wanted or key in meshes:continue
            mesh=solid_mesh(data,parts,names,alpha,wanted[key])
            if mesh is not None:meshes[key]=simplify(mesh,64 if wanted[key] else 500)
        print('decoded solids',len(meshes),flush=True)
        grid=collections.defaultdict(list);counts=collections.Counter();details=collections.Counter();misses=collections.Counter()
        owned=collections.Counter()
        for section,name,keys,lo,hi,pos,rot,owner in plants:
            candidates=[meshes[k] for k in dict.fromkeys(keys) if k in meshes and len(meshes[k])<=15000]
            if not candidates:misses[(name,'no mesh')]+=1;continue
            # Use a detailed valid LOD for slender props, economical geometry for large scenery.
            # Try other native LODs if the first does not match the placement bounds.
            if detail_prop(name) and not tree_prop(name) and any(w in name.lower() for w in ('sign','sgn','lamp','light','pole','fwy','post')):
                candidates.sort(key=lambda t:(len(t)>350,-len(t) if len(t)<=350 else len(t)))
            else:candidates.sort(key=len)
            transformed=None
            for tri in candidates:
                world=tri@rot+pos
                if np.any(world<lo-2) or np.any(world>hi+2):continue
                transformed=world;break
            if transformed is None:misses[(name,'bounds')]+=1;continue
            cross=np.cross(transformed[:,1]-transformed[:,0],transformed[:,2]-transformed[:,0])
            # Remove nearly degenerate or thin flat ground-like triangles only.
            valid=np.linalg.norm(cross,axis=1)>.0001
            transformed=transformed[valid]
            if not len(transformed):continue
            cells=np.floor(transformed.mean(axis=1)[:,:2]/64).astype(np.int32)
            for cell in np.unique(cells,axis=0):
                mask=np.all(cells==cell,axis=1)
                # Slender street furniture gets its own priority bin, separate from vegetation.
                group=0 if detail_prop(name) and not tree_prop(name) else 1
                grid[(*map(int,cell),group)].append((transformed[mask],owner))
            if owner!=65535:owned[owner]+=len(transformed)
            counts[name.split('_')[0]]+=1
            if detail_prop(name):details[name]+=1
        print('valid placed caster counts',dict(counts),'cells',len(grid),flush=True)
        print('detail casters',details.most_common(30),flush=True)
        print('missing casters',misses.most_common(80),flush=True)
        print('missing lamp/sign',[(n,c) for n,c in misses.most_common() if any(w in n[0].lower() for w in ('lamp','sign','sgn','light','pole','post'))][:80],flush=True)
        # Fixed 1/32-unit quantization relative to each 64m tile; per-cell
        # z origin chosen from actual geometry, never a camera-dependent position.
        records=[]
        for (x,y,group),parts in sorted(grid.items()):
            triangles=np.concatenate([p[0] for p in parts])
            owners=np.concatenate([np.full(len(p[0]),p[1],dtype='<u2') for p in parts])
            z=float(np.floor(triangles[:,:,2].min()))
            origin=np.array([x*64,y*64,z],dtype=np.float32)
            quant=np.rint((triangles-origin)*32)
            valid=np.all((quant>=-32768)&(quant<=32767),axis=(1,2))
            quant=quant[valid].astype('<i2');owners=owners[valid]
            # Small independent batches prevent dense building cells from consuming
            # the entire budget before nearby poles, signs and trees are admitted.
            for start in range(0,len(quant),1024 if group==0 else 2048):
                end=start+(1024 if group==0 else 2048);records.append((x,y,z,group,quant[start:end],owners[start:end]))
        out.parent.mkdir(parents=True,exist_ok=True)
        with out.open('wb') as f:
            if rows:
                f.write(struct.pack('<8sIII',b'NFSCWS15',3,len(records),len(rows)))
                for section,ordinal,flags in rows:f.write(struct.pack('<HHH',section,ordinal,flags))
            else:f.write(struct.pack('<8sII',b'NFSCWS15',2,len(records)))
            for x,y,z,group,q,owners in records:
                f.write(struct.pack('<iifII',x,y,z,len(q),group));f.write(q.tobytes())
                if rows:f.write(owners.tobytes())
        print('owned casters',len(owned),'owned triangles',sum(owned.values()),flush=True)
        print('triangles',sum(len(r[4]) for r in records),'batches',len(records),'bytes',out.stat().st_size,flush=True)

def audit_w2c_owners(data,rows):
    if not rows:raise ValueError('W2C owner mode requires the matching main L5RA.BUN')
    seen=set()
    for parts in containers(data,0x80034100):
        c={k:(a,s) for k,a,s in parts}
        if not all(k in c for k in (0x34101,0x34103,0x34106)):continue
        h,hs=c[0x34101];o,os=c[0x34106];v,vl=span(*c[0x34103])
        if hs<16 or os%4 or vl%96:raise ValueError('invalid W2C scenery binding chunk')
        section=struct.unpack_from('<I',data,h+12)[0]
        for owner,ordinal in struct.iter_unpack('<HH',data[o:o+os]):
            if owner>=len(rows) or owner in seen:raise ValueError('invalid or duplicate W2C owner ID')
            rs,ro,_=rows[owner]
            if rs!=section or ro>=vl//96 or ordinal not in (0,ro):raise ValueError('W2C main-track and streamed scenery tables disagree')
            seen.add(owner)
    if len(seen)!=len(rows):raise ValueError('incomplete W2C scenery ownership')
    print('Verified W2C owner bindings',len(seen),flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('stream',type=Path);p.add_argument('output',type=Path);p.add_argument('--track',type=Path,help='Matching L5RA.BUN for destructible ownership; omit for static-only meshes');p.add_argument('--w2c',action='store_true');a=p.parse_args()
    extract(a.stream,a.output,a.track,a.w2c)
