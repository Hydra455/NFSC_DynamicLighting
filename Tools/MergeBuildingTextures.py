"""Merge two exact-fingerprint texture catalogs; preserve both map profiles."""
import re
import sys
from pathlib import Path

def load(path):
    entries={}
    for line in path.read_text().splitlines():
        match=re.fullmatch(r'\s*\{(\d+,\d+,D3DFMT_DXT[135],0x[0-9A-Fa-f]+ull,0x[0-9A-Fa-f]+ull),(\d+),"([^"\n]+)"\},',line)
        if match:
            key,mode,name=match.groups()
            entries[key]=(int(mode),name)
    assert entries,path
    return entries

stock,new,out=map(Path,sys.argv[1:])
entries=load(stock)
old_count=len(entries)
for key,value in load(new).items():
    if key in entries and entries[key][0]!=value[0]:
        raise ValueError(f'conflicting classification for {key}')
    entries.setdefault(key,value)
lines=['#pragma once','struct BuildingTextureKey { unsigned width,height; D3DFORMAT format; uint64_t sample,full; unsigned mode; const char* name; };','inline constexpr BuildingTextureKey buildingTextures[]{']
for key,(mode,name) in sorted(entries.items()):
    lines.append(f'    {{{key},{mode},"{name}"}},')
lines.append('};')
out.write_text('\n'.join(lines)+'\n')
print(f'{old_count} stock fingerprints + {len(entries)-old_count} new = {len(entries)} total')
