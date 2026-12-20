# SmoothHalf — plugin half-time yang smooth (VST3)

Effect buat FL Studio: bikin audio jadi half-time ala tape (pitch turun 1 oktaf),
transisinya mulus (glide), dan tetap nempel ke beat karena di-sync ke tempo host.

## Cara dapetin file .vst3
### Opsi A — tanpa install apa-apa (GitHub Actions)
1. Upload folder ini ke repo GitHub baru.
2. Tab **Actions** → workflow "Build VST3 (Windows)" jalan otomatis.
3. Download artifact `SmoothHalf-VST3`.

### Opsi B — build sendiri di Windows
Butuh Visual Studio (workload "Desktop development with C++") + CMake.
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target SmoothHalf_VST3
```
Hasil: `build/SmoothHalf_artefacts/Release/VST3/SmoothHalf.vst3`

## Install di FL Studio
1. Copy `SmoothHalf.vst3` ke `C:\Program Files\Common Files\VST3\`
2. FL Studio → Plugin Database → **Manage plugins** → **Find installed plugins**
3. Pasang di mixer insert: Slot → pilih SmoothHalf.

## Parameter (semua bisa di-automate)
| Param | Fungsi |
|---|---|
| **Half Time** | Tombol on/off. Tinggal di-automate / klik pas drop. |
| **Speed** | Kecepatan target. 0.5 = half-time, 0.25 = quarter. |
| **Glide** | Lama transisi normal ↔ half (ms). Besar = tape-stop halus, kecil = langsung. |
| **Window** | Panjang siklus yang di-sync ke tempo (1/16 … 2 Bar). Tiap siklus, audio "ngejar" balik ke live lewat crossfade supaya ritme tetap pas beat. `Free` = pakai Free ms. |
| **Free ms** | Panjang siklus kalau Window = Free (atau host tidak kasih tempo). |
| **Crossfade** | Lama crossfade saat reset siklus. Naikin kalau kerasa ada "klik" di material tertentu. |
| **Mix / Output** | Dry-wet dan level keluar. |

## Tips
- Buat half-time drop klasik: Window = 1/2 atau 1 Bar, Speed 0.5, Glide 150–400 ms, automate Half Time.
- Mix < 100% bikin layer half-time di atas sinyal asli.
