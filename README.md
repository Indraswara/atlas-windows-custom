# ATLAS Windows — C++ native `.exe`

Executable siap pakai:

```text
dist/AtlasWindows.exe
```

Ditulis dalam **C++17 + Win32 API**, target **Windows 64-bit**. Salin file `.exe`
ke Windows dan jalankan dengan double-click. Build ini menautkan runtime C++
secara statis dan hanya mengimpor DLL sistem Windows, termasuk HID dan SetupAPI.
Tidak memerlukan Python, DLL MinGW tambahan, atau DLL aplikasi vendor.

## Penggunaan

1. Sambungkan mouse ATLAS melalui kabel USB atau receiver USB.
2. Jalankan `AtlasWindows.exe`, lalu pilih perangkat dari daftar atas.
3. Pilih tab **DPI / Sensor**, **Polling rate**, **Lighting**, atau **Buttons**.
4. Gunakan **Preview packets** untuk melihat report yang akan dikirim.
5. **Send current tab** mengirim hanya pengaturan pada tab yang dipilih.

Pengaturan di GUI berasal dari profil lokal, bukan pembacaan konfigurasi mouse.
Tab **Profiles / Info** menyediakan load/save profil `.atlas` dan default asli.
Load/save, preview, refresh perangkat, dan membuka aplikasi tidak mengirim
konfigurasi. Tombol Send melakukan transfer HID pada perangkat yang dipilih.

## Fitur

- Delapan tahap DPI 50–24000, tahap aktif, mask enable, dan warna tiap tahap.
- Angle snap dan ripple control.
- Polling rate 125, 250, 500, dan 1000 Hz.
- RGB mode, brightness, speed, dan color picker Windows.
- Pemetaan 18 slot tombol/gesture dengan tabel asli yang dipulihkan.
- Profil lokal `.atlas`, validasi input, dan pratinjau paket.
- Komunikasi langsung `HidD_SetFeature`, tanpa DLL vendor.

Perangkat yang dipilih oleh kode:
- Kabel: `VID 1d57`, `PID 2112`.
- Receiver: `VID 1d57`, `PID fa60`.
- HID usage page `0x0b`, usage `0`.

## Status

**Versi awal 0.1.0; rekonstruksi parsial.**

Sudah diverifikasi:
- Kompilasi menjadi **PE32+ x86-64 Windows GUI executable**.
- **22 assertion** format paket/validasi/profil lulus, baik pada pengujian host
  maupun self-test `.exe` melalui Wine.
- Smoke test GUI `.exe` melalui Wine: pembuatan kontrol, pergantian lima tab,
  pembacaan nilai profil, dan empat pembentuk paket.
- Pemeriksaan import: hanya DLL sistem Windows, tanpa runtime MinGW tambahan.

Belum diverifikasi pada Windows fisik: deteksi perangkat, efek pengaturan pada
mouse, persistensi firmware, dan acknowledgement/retry wireless. Transfer yang
berhasil dilaporkan sebagai *sent*, bukan konfirmasi bahwa firmware menerapkannya.
Tes rekonstruksi tidak mengirim pengaturan mouse.

Belum tersedia: macro/custom shortcut editor, Bluetooth GATT, baterai, debounce,
sleep, profil otomatis per aplikasi, tray integration, dan impor `.pro` asli.
Label mode lampu masih provisional; ID numeriknya mengikuti pembentuk paket asli.
Format `.atlas` versi C++ berbeda dari JSON profil versi Linux.

## Source dan build

Semua source berada di folder `atlas-windows`, terpisah dari versi Linux.
`src/tables.hpp` sudah disertakan sehingga build tidak membutuhkan folder Linux.

### Linux + MinGW-w64

Dengan compiler `x86_64-w64-mingw32-g++` dan `windres` tersedia:

```sh
make test
make
```

Hasil: `dist/AtlasWindows.exe`.

Compiler dapat dipilih secara eksplisit:

```sh
make CROSS=/path/to/x86_64-w64-mingw32-g++ WINDRES=/path/to/x86_64-w64-mingw32-windres
```

### Windows + Visual Studio / CMake

Jalankan pada Developer Command Prompt dengan CMake dan Windows SDK:

```bat
cmake -S . -B build-vs -A x64
cmake --build build-vs --config Release
ctest --test-dir build-vs -C Release --output-on-failure
```

Hasil yang diharapkan: `build-vs\Release\AtlasWindows.exe`. Rute MSVC disediakan
tetapi belum diuji di lingkungan ini; build yang dikirim dibuat dengan MinGW-w64.

### Self-test executable

```bat
AtlasWindows.exe --self-test result.txt
AtlasWindows.exe --smoke-test gui-result.txt
```

Smoke test otomatis menutup GUI dan tidak mengirim konfigurasi. Pemeriksaan PE
dan digest build tersedia di `dist/verification.json`.

## Isi source

- `src/main.cpp`: GUI Windows dan operasi profil.
- `src/hid.hpp`: enumerasi HID, pemilihan interface, dan transfer Windows.
- `src/protocol.hpp`: validasi dan pembentuk report.
- `src/profile.hpp`: parser/serializer format `.atlas`.
- `src/tables.hpp`: konstanta protokol hasil pemulihan.
- `src/atlas.rc`, `src/atlas.manifest`: metadata executable dan manifest.
- `tests/`, `src/selftest.hpp`: pengujian format dan profil.
- `RECONSTRUCTION.md`: hubungan kode dengan bukti REA sebelumnya.
