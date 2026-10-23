"""Freeze the SHA-anchored ATLAS protocol data as C++ constants."""
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
source = Path(sys.argv[1]) if len(sys.argv) > 1 else root.parent / 'atlas-linux/atlas/tables.json'
data = json.loads(source.read_text())
assert data['source_sha256'] == '52506d3d2172e5e5cdf8fe5e0a7b50169537823fe9e1e8a17189ac217ccb25f5'
lines = ['// Generated from the exact REA-analyzed Mouse.exe constant tables.',
         '// SHA-256: ' + data['source_sha256'], '#pragma once', '#include <array>',
         '#include <cstdint>', 'namespace atlas {',
         'inline constexpr std::array<uint8_t, 341> dpiTable = {']
for i in range(0, 341, 16):
    lines.append('    ' + ', '.join(map(str, data['dpi'][i:i+16])) + ',')
lines += ['};', 'struct ButtonEncoding { int code; std::array<uint8_t, 3> bytes; };',
          'inline constexpr std::array<ButtonEncoding, 63> buttonTable = {{']
for key, values in data['buttons'].items():
    lines.append('    {' + key + ', {' + ', '.join(map(str, values)) + '}},')
lines += ['}};', 'inline constexpr std::array<int, 18> defaultButtons = {' + ', '.join(map(str, data['default_buttons'])) + '};', '}']
(root / 'src/tables.hpp').write_text('\n'.join(lines) + '\n')
print('Generated src/tables.hpp')
