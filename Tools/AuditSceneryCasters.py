"""Regression checks against the stock Carbon STREAML5RA.BUN scenery data."""
import collections
import mmap
import struct
import sys
from pathlib import Path
import numpy as np
import ExtractTrackShadowMesh as extractor


def audit(path):
    with path.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        fixtures = {'XOs_StreetLightD_1b_00', 'XOu_ParkLampA_1b_00',
                    'XOu_FlagpoleB_1b_00', 'XSu_MazdaRX8Posts_1b_00'}
        entries = [p for p in extractor.placements(data) if p[1] in fixtures]
        counts = collections.Counter(p[1] for p in entries)
        assert counts['XOs_StreetLightD_1b_00'] >= 2200
        assert counts['XOu_ParkLampA_1b_00'] == 658
        assert counts['XOu_FlagpoleB_1b_00'] >= 141
        wanted = {k for p in entries for k in p[2] if k}
        names, alpha = extractor.texture_names(data)
        meshes = {}
        for parts in extractor.containers(data, 0x80134010):
            if not parts or parts[0][0] != 0x134011:
                continue
            h, s = extractor.span(parts[0][1], parts[0][2])
            if s < 144:
                continue
            key = struct.unpack_from('<I', data, h+16)[0]
            if key in wanted and key not in meshes:
                mesh = extractor.solid_mesh(data, parts, names, alpha, False)
                if mesh is not None:
                    meshes[key] = mesh
        matched = collections.Counter()
        for _, name, keys, lo, hi, pos, rot in entries:
            for key in keys:
                if key not in meshes:
                    continue
                world = meshes[key] @ rot + pos
                if np.all(world >= lo-2) and np.all(world <= hi+2):
                    matched[name] += 1
                    break
        for name in fixtures:
            assert matched[name] >= counts[name]*.98, (name, matched[name], counts[name])
        assert 0x80251724 in meshes  # original park lamp, 399 indices plus alignment
        print('Native caster placements:', dict(counts))
        print('Bound-validated native meshes:', dict(matched))


if __name__ == '__main__':
    audit(Path(sys.argv[1]))
