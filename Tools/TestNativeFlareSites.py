import re
import struct
import sys
from pathlib import Path

exe = Path(sys.argv[1]).read_bytes()
source = (Path(__file__).parent.parent / "NativeFlares.h").read_text()
pe = struct.unpack_from("<I", exe, 60)[0]
count = struct.unpack_from("<H", exe, pe + 6)[0]
table = pe + 24 + struct.unpack_from("<H", exe, pe + 20)[0]
sections = [struct.unpack_from("<8sIIII", exe, table + n * 40) for n in range(count)]
_, _, rva, size, offset = next(row for row in sections if row[0].rstrip(b"\0") == b".text")
data = exe[offset:offset+size]
image_base = struct.unpack_from("<I", exe, pe + 24 + 28)[0]
resolved = {}
for name, call_offset in (("world", 32), ("pool", 29), ("vehicle", 8), ("flags", 6), ("flags2", 4)):
    tokens = re.search(r"const int " + name + r"\[\]\{([^}]+)\}", source).group(1).split(",")
    pattern = [int(token.strip(), 0) for token in tokens]
    regex = b"".join(b"." if x < 0 else re.escape(bytes([x])) for x in pattern)
    hits = list(re.finditer(regex, data, re.DOTALL))
    assert len(hits) == 1, (name, len(hits))
    pos = hits[0].start() + call_offset
    if name.startswith("flags"):
        resolved[name] = struct.unpack_from("<I", data, pos)[0]
        if name == "flags":
            resolved["off"] = struct.unpack_from("<I", data, pos + 20)[0]
    else:
        assert data[pos] == 0xE8
        target = pos + 5 + struct.unpack_from("<i", data, pos + 1)[0]
        assert data[target:target+9] == bytes.fromhex("55 8b ec 83 e4 f0 6a ff 68")
        assert data[target+0xab:target+0xaf] == bytes.fromhex("0f be 46 2c")
        resolved[name] = image_base + rva + target
assert resolved["world"] == resolved["pool"] == resolved["vehicle"]
target = resolved["world"] - image_base - rva
assert data[target+0x2c:target+0x2f] == bytes.fromhex('8b5008')
assert data[target+0x71:target+0x81] == bytes.fromhex('8b5840ddd88b43588b750c85f68b4b54')
assert data[target+0x85:target+0x88] == bytes.fromhex('8b4350')
assert data[target+0x4b8:target+0x4c1] == bytes.fromhex('8b4b48d94340d94344')
assert b'EVIEW_PLAYER1\0' in exe
assert resolved["off"] == resolved["flags2"] == resolved["flags"] + 4
print("Verified three unique native flare call sites and both native headlight-state reads")
