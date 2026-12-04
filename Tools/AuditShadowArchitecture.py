"""Reproduce the native MW/Carbon effect and scenery-format comparison."""
import argparse
import mmap
import struct
from pathlib import Path
from ExtractTrackShadowMesh import containers

def audit(exe,idb,track,stride,index_pos):
    executable=exe.read_bytes()
    database=idb.read_bytes()
    effects=['IDI_SHADOW_CG_FX','IDI_SHADOW_MAP_MESH_FX','IDI_SHADOW_MAP_MESH_DEPTH_FX','IDI_CAR_SHADOW_MAP_FX']
    print(exe.name, 'UTF16 resource names:',{name:name.encode('utf-16le') in executable for name in effects})
    print('ASCII effect/technique markers:',{name:name.encode() in executable for name in ['IDI_SHADOW_CG_FX','CAST_SHADOW_MAP','world_reflect_shadow_2_0','world_reflect_shadowhw_2_0']})
    print('Native IDB tokens:',{name:name.encode() in database for name in ['DrawAmbientShadow','ShadowMapMeshSlotPool','aCast_shadow_ma','Shadowmap1']})
    sections=instances=named=0
    with track.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        for parts in containers(data,0x80034100):
            c={k:(a,s) for k,a,s in parts}
            if not all(k in c for k in (0x34101,0x34102,0x34103)):continue
            a,l=c[0x34102];v,s=c[0x34103];pad=(-v)%16
            if not l or l%72 or s<pad or (s-pad)%stride:continue
            sections+=1
            for i in range(v+pad,v+s,stride):
                j=struct.unpack_from('<H',data,i+index_pos)[0]
                if j>=l//72:continue
                instances+=1
                name=data[a+j*72:a+j*72+24].split(b'\0')[0].lower()
                if b'shadow' in name:named+=1
    print(track.name, 'valid sections:',sections,'indexed instances:',instances,'named shadow instances:',named)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    for arg in ('mw_exe','mw_idb','mw_track','carbon_exe','carbon_idb','carbon_track'):p.add_argument(arg,type=Path)
    a=p.parse_args()
    audit(a.mw_exe,a.mw_idb,a.mw_track,64,62)
    audit(a.carbon_exe,a.carbon_idb,a.carbon_track,96,28)
