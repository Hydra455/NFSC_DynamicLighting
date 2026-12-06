import argparse
import mmap
import re
import struct
from pathlib import Path


def chunks(data, start, end):
    while start + 8 <= end:
        kind, size = struct.unpack_from('<II', data, start)
        finish = start + 8 + size
        if finish > end:
            return
        yield kind, start + 8, finish
        start = finish


def category(name):
    if name.endswith(('_N', '_R', '_S')) or 'TRACKBARRIER' in name:
        return 0
    # W2C's World map also contains Rockport skyline and World-era fixtures.
    if name.startswith(('PAN_ROCKPORTCITY_', 'PAN_KEMPTON_BLDS_', 'PAN_CANNERYBLDS_', 'PAN_CP_AMUSEMENTBLDS_')):
        return 6
    if name.startswith('NH_OBJ_') and 'NEON' in name:
        return 2
    if name in ('ARC_WINDOWGLOWA_01_D',):
        return 1
    if name in ('ARC_CEILINGLIGHT','ARC_CEILINGLIGHT2','ARC_LIGHTC2PARK_01','ARC_LIGHTC2PARK_01_D',
                'ARC_STADIUMLIGHTS01_GL','ARC_TUNROOFLIGHT','ARC_TUNYELLOWLIGHTS','OBJ_PARKADELIGHTA_01_D',
                'OBJ_RTTUNNELLIGHTS_01','OBJ_TUNNEL_LIGHT_A_MM','OBJ_TUNNEL_LIGHT_B_MM','OBJ_TUNNEL_LIGHT_C_MM',
                'TUN_TUNNELLIGHT','OBJ_LIGHTBULB_01_D','OBJ_CARWASHLIGHT','OBJ_CT_CARWASHLIGHTS',
                'OBJ_ETHNICSTREETLIGHT','OBJ_STREETLIGHTA_01','OBJ_STREETLIGHT_01','OBJ_METAL_LIGHTFIXTURE_01_D'):
        return 3
    if name in ('OBJ_HALLWENSKELETONNEON_01_D','OBJ_CHRISTMASLIGHTS_01_D','OBJ_CHRISTMASLIGHTS_02_D',
                'OBJ_ROPELIGHT_01_D','OBJ_XMASROPELIGHT_01_D','OBJ_XMASROPELIGHT_02_D','OBJ_XMASSTREETTREELIGHTS_01_D','ORG_XTREETILINGLIGHTS_01'):
        return 2
    if name in ('TRS_DAMWATERFALL_01_D','TRS_WATERFALL_02_D','TRS_WATERFALL_03_D','TRS_WATERFALL_04_D','TRT_SANDA_WATER_01_D','ANM_WATERA_'):
        return 7
    if name.startswith('PAN_OCEANWATER_') and name.endswith('_D'):
        return 7
    if name.startswith('TRS_WATERA_') and (name.endswith('_D') or re.fullmatch(r'TRS_WATERA_ANIM\d{3}', name)):
        return 7
    if name.startswith(('PAN_BLDS_', 'PAN_CASINO_BLDS_', 'PAN_CITY_GRID_', 'PAN_CITY_TOWERS_', 'PAN_COASTLINE_CITYA_', 'PAN_EXOTIC_LANDMARKS_', 'PAN_MUSCLE_BLDS_', 'PAN_SANTEFECITY_', 'PAN_TUNER_BLDS_', 'PAN_HWYGRID_')):
        return 6
    if name.endswith('_D') and name.startswith(('TRN_PAVA_', 'TRN_PAVB_', 'TRN_PAVC_', 'TRN_CDPAVB_', 'TRN_CDCONC_', 'TRN_CONC_', 'TRN_CONCRETEHORIZCUT_', 'TRN_CDCONCHORIZCUT_', 'TRN_PAV_OLDCRACKED_', 'TRS_PAVA_', 'TRS_PAVB_', 'TRS_PAVPARKING_')):
        return 5
    if name.endswith('_I'):
        return 4
    if name.startswith(('SFX_FLAREGREEN_', 'SFX_FLARE_SMALLRED_')):
        return 4
    if name.startswith(('PAN_SEARCHLIGHT','PAN_GLOW','SFX_FLARE_LIGHT','SFX_FLARE_SMALL','SFX_FLARE_TILEABLE','SFX_HWYSIGNSPOTLIGHTS')):
        return 4
    if name.startswith(('SGN_CASINO','SGN_A_OLDCASINOTICKER')) and ('_ANIM' in name or 'TICKER' in name):
        return 2
    if name.startswith(('SGN_CASINOWINDOW','SGN_STRIPMALLLIT')):
        return 1
    if name in ('OBJ_LIGHTSTREET_01_D','ARC_METAL_STADIUMLIGHTS_01_D'):
        return 3
    if name.startswith(('ARC_LIGHT_', 'OBJ_LIGHT_')) and name not in ('OBJ_LIGHT_RED_01_D',):
        return 3
    if re.match(r'ARC_.*(?:WINDOW.*(?:LIT|LIGHTED)|LITWINDOW|WINLIT)', name) or name.startswith('SFX_LITWINDOW'):
        return 1
    if name.startswith(('SGN_', 'ARC_NEON', 'SFX_NEON', 'SFX_A_NEON', 'OBJ_COINNEON', 'OBJ_PURSE_NEON')) and ('NEON' in name or 'GLOW' in name or 'STARLIGHTSTRIP' in name):
        return 2
    return 0


def fingerprints(pixels, block):
    def hash_bytes(it):
        h = 14695981039346656037
        for b in it:
            h = ((h ^ b) * 1099511628211) & 0xffffffffffffffff
        return h
    blocks = len(pixels) // block
    sample = b''.join(pixels[i*block:i*block+block] for i in ((blocks-1)*j//15 for j in range(16)))
    return hash_bytes(sample), hash_bytes(pixels)


def extract(data):
    result = {}
    cursor = packs = 0
    while (p := data.find(b'\x00\x001\xb3', cursor)) >= 0:
        cursor = p + 4
        end = p + 8 + struct.unpack_from('<I', data, p+4)[0]
        if end > len(data) or end-p > 4*1024*1024:
            continue
        info = {k:(a,b) for k,a,b in chunks(data,p+8,end)}
        if not all(k in info for k in (0x33310002,0x33310004,0x33310005)):
            continue
        ks,ke=info[0x33310002]
        hs,he=info[0x33310004]
        fs,fe=info[0x33310005]
        n=(ke-ks)//8
        if not n or fe-fs != n*24:
            continue
        dp=data.find(b'\x00\x002\xb3',end,min(end+256,len(data)))
        if dp<0:
            continue
        de=dp+8+struct.unpack_from('<I',data,dp+4)[0]
        if de>len(data):
            continue
        payload=next(((a,b) for k,a,b in chunks(data,dp+8,de) if k==0x33320002),None)
        if not payload:
            continue
        ds=(payload[0]+127)&~127
        h=hs+12
        records=[]
        for i in range(n):
            if h+77>he or data[h:h+4]!=data[ks+i*8:ks+i*8+4]:
                break
            ln=data[h+76]
            name=data[h+77:h+77+ln].split(b'\0')[0].decode('ascii','replace')
            fmt=data[fs+i*24+12:fs+i*24+16]
            w,ht=struct.unpack_from('<HH',data,h+28)
            offset,size=struct.unpack_from('<IxxxxI',data,h+8)
            top=struct.unpack_from('<I',data,h+24)[0]
            mode=category(name)
            if mode and fmt in (b'DXT1',b'DXT3',b'DXT5') and 4<=w<=2048 and 4<=ht<=2048:
                block=8 if fmt==b'DXT1' else 16
                length=((w+3)//4)*((ht+3)//4)*block
                if length==top and length<=size and ds+offset+size<=payload[1]:
                    pixels=data[ds+offset:ds+offset+length]
                    sample,full=fingerprints(pixels,block)
                    records.append(((w,ht,fmt.decode(),sample,full), (mode,name)))
            h+=89+ln
        if h!=he+12:
            continue
        packs+=1
        for key,value in records:
            result[key]=value
    return packs,result


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('stream',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    with args.stream.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        packs,records=extract(data)
    assert records
    lines=['#pragma once','struct BuildingTextureKey { unsigned width,height; D3DFORMAT format; uint64_t sample,full; unsigned mode; const char* name; };','inline constexpr BuildingTextureKey buildingTextures[]{']
    for (w,h,fmt,sample,full),(mode,name) in sorted(records.items()):
        lines.append(f'    {{{w},{h},D3DFMT_{fmt},0x{sample:016X}ull,0x{full:016X}ull,{mode},"{name}"}},')
    lines.append('};')
    args.output.write_text('\n'.join(lines)+'\n')
    print(f'{packs} texture packs, {len(records)} fingerprints, {len(set(v[1] for v in records.values()))} names')
