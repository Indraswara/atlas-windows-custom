# Windows reconstruction provenance

This is a newly written C++/Win32 client based on the same shipped-artifact
evidence used for the Linux reconstruction. It is not the original recovered
C++ source, and passing tests do not establish complete application equivalence.

Original `Mouse.exe` SHA-256:
`52506d3d2172e5e5cdf8fe5e0a7b50169537823fe9e1e8a17189ac217ccb25f5`.

Original `hiddriver_1.dll` / `hiddriver_2.dll` SHA-256:
`f9efbf0630218b3e13e894b132d77ceb16113acef1bc841e25af8ce57eac39f4`.

The REA evidence bundle is preserved at `../atlas-original/rea-evidence.json`.
It is an analysis reference only; the Windows build and executable do not load it.

## Reused observed native anchors

| Port responsibility | Original anchor | REA Evidence ID |
|---|---|---|
| VID/PID pairs | Mouse `0x407d20` | `ev_4bffc5b521047b592c6dff8c7bb0db216a4f220270669cd2fed432032d2420ad` |
| Feature interface usage page 11, usage 0 | DLL `0x10001d70` | `ev_e5a6e0368aa62e11e0e9acae2e4a19efe705c278f8d7587d280c2a194f861117` |
| Exact SetFeature length | DLL `0x10002340` | `ev_5ea3f23c187282d422a3a5bc373a190d58573a970cb404004b96e9b1642c7b4d` |
| DPI and button reports | Mouse `0x4142a0`, `0x414930` | `ev_77d990a571d078c8acf5057b08cb3950123a8fbcdf85e184a6993ac2d0ca7643` |
| RGB and polling reports | Mouse `0x413f50` | `ev_a18e5306bbe9c7594d42bd757ef2d1a6d25793dcaeef3168c5bb9c966af339d5` |
| Original defaults | Mouse `0x4159f0` | `ev_15236da8ec979eb10549dc6be8a3aad392464d329a58d9015cb8af8ef80cf495` |
| Nonuniform DPI conversion | Mouse `0x411860` | `ev_458f8d608428b8f31993ee27847778b4766b199ca2f458e641875821735bcd2f` |
| Button labels | Mouse `0x411e60` | `ev_5c98d04956bdd5d98f23b01e08771f0fc905871f14e4adf10b52f0b31285eea9` |
| Lookup-table mapping | Mouse `0x41d444` -> file offset 113220 | `ev_61837e6362792ada9cdf0c05452861fca587b147eac294de74886097b1edcae0` |

## Design choices

- Native Unicode Win32 controls replace the original DuiLib GUI.
- Windows HID/SetupAPI replace vendor DLL loading; input is validated and device
  identity and usage are rechecked before each transfer.
- C++ runtime is statically linked. DLL imports are Windows system libraries.
- Profiles use a strict versioned text format, distinct from original `.pro`
  files and the Linux client's JSON. Unknown, duplicate and missing fields fail.
- Sending is asynchronous to keep the GUI responsive; only the current tab is sent.
- Like the Linux reconstruction, this version sends once. The original wireless
  sender has retry/ACK handling that remains unverified and is not reproduced.

## Boundaries

Static packet fixtures and host/Windows executable self-tests cover the selected
packet layouts and profile validation. GUI smoke tests run under Wine, not on a
physical Windows installation. They never exercise SET_FEATURE. Physical-device
effects, Windows HID enumeration against the real receiver, firmware persistence,
wireless acknowledgements, and USB connection changes during transfers remain
unverified. Bluetooth, macro execution and original profile formats are out of
the implemented v0.1.0 boundary.

Windows build toolchain used in this session: MinGW-w64 GCC 13-posix, x86_64.
The toolchain was extracted to `/tmp/opencode/atlas-mingw` from distribution
packages, with no system-wide installation. Runtime tests use an isolated Wine
prefix at `/tmp/opencode/atlas-wine`.
