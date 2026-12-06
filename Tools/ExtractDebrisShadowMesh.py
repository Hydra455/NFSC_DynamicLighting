"""Build local-space rigid prop caster geometry and owner associations."""
import argparse
import mmap
import struct
from pathlib import Path
import numpy as np
import ExtractTrackShadowMesh as e

def build(stream, track, output,w2c=False):
    rows=e.override_rows(track)
    with stream.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        if w2c:e.audit_w2c_owners(data,rows)
        owners=[p for p in e.placements(data,rows,w2c) if p[-1]!=65535]
        wanted={}
        for _,name,keys,*_ in owners:
            for key in keys:
                if key:wanted[key]=wanted.get(key,False) or e.tree_prop(name)
        names,alpha=e.texture_names(data);meshes={}
        for parts in e.containers(data,0x80134010):
            if not parts or parts[0][0]!=0x134011:continue
            h,s=e.span(parts[0][1],parts[0][2])
            if s<144:continue
            key=struct.unpack_from('<I',data,h+16)[0]
            if key not in wanted or key in meshes:continue
            mesh=e.solid_mesh(data,parts,names,alpha,wanted[key])
            if mesh is None:continue
            mesh=e.simplify(mesh,160)
            if not len(mesh) or len(mesh)>512 or np.max(abs(mesh))>128:continue
            meshes[key]=mesh.astype('<f4')
        associations=[]
        for _,name,keys,lo,hi,pos,rot,owner in owners:
            for key in dict.fromkeys(keys):
                if key not in meshes:continue
                mesh=meshes[key];world=mesh@rot+pos
                if np.any(world<lo-2) or np.any(world>hi+2):continue
                associations.append((owner,key,pos))
        with output.open('wb') as f:
            f.write(struct.pack('<8sII',b'NFSCSM30',len(meshes),len(associations)))
            for key,mesh in sorted(meshes.items()):
                f.write(struct.pack('<II',key,len(mesh)));f.write(mesh.tobytes())
            for owner,key,pos in associations:f.write(struct.pack('<II3f',owner,key,*pos))
        print('models',len(meshes),'triangles',sum(len(m) for m in meshes.values()),'owner associations',len(associations),'bytes',output.stat().st_size)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('stream',type=Path);p.add_argument('track',type=Path);p.add_argument('output',type=Path);p.add_argument('--w2c',action='store_true');a=p.parse_args();build(a.stream,a.track,a.output,a.w2c)
