"""Inspect the built PE and its direct imports without executing the executable."""
from pathlib import Path
import hashlib
import json
import struct

root = Path(__file__).resolve().parents[1]
path = root / 'dist/AtlasWindows.exe'
data = path.read_bytes()
assert data[:2] == b'MZ'
pe = struct.unpack_from('<I', data, 0x3c)[0]
assert data[pe:pe+4] == b'PE\0\0'
machine, count = struct.unpack_from('<HH', data, pe + 4)
optional_size = struct.unpack_from('<H', data, pe + 20)[0]
optional = pe + 24
assert machine == 0x8664, 'Expected AMD64 Windows executable'
assert struct.unpack_from('<H', data, optional)[0] == 0x20b, 'Expected PE32+'
assert struct.unpack_from('<H', data, optional + 68)[0] == 2, 'Expected Windows GUI subsystem'


def offset(rva):
    for i in range(count):
        row = optional + optional_size + i * 40
        _, start, size, raw = struct.unpack_from('<IIII', data, row + 8)
        if start <= rva < start + size:
            return raw + rva - start
    raise ValueError(f'Unmapped RVA {rva:x}')


imports_rva = struct.unpack_from('<I', data, optional + 112 + 8)[0]
position = offset(imports_rva)
imports = []
while True:
    row = struct.unpack_from('<5I', data, position)
    if not any(row):
        break
    start = offset(row[3])
    end = data.index(0, start)
    imports.append(data[start:end].decode('ascii'))
    position += 20
allowed = {'comctl32.dll', 'comdlg32.dll', 'gdi32.dll', 'hid.dll', 'kernel32.dll',
           'msvcrt.dll', 'setupapi.dll', 'shell32.dll', 'user32.dll'}
assert {name.lower() for name in imports} <= allowed, imports
assert 'hid.dll' in {name.lower() for name in imports}
result = {'file': path.name, 'format': 'PE32+', 'architecture': 'x86_64', 'subsystem': 'Windows GUI',
          'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest(), 'direct_imports': imports,
          'non_system_runtime_dlls': [], 'hardware_effects_verified': False}
for name in ('windows-self-test.txt', 'windows-gui-smoke-test.txt'):
    report = root / 'build' / name
    if report.exists():
        result[name] = report.read_text().strip()
(root / 'dist/verification.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result, indent=2))
