# hardware/

Semua desain fisik alat AURA.

> 🚧 Belum ada desain. Isi menyusul setelah spek komponen fix.

## Rencana isi

| Folder | Isi |
|---|---|
| `schematic/` | Skematik rangkaian |
| `pcb/` | File PCB dan file Gerber buat produksi |
| `bom/` | Bill of Materials: daftar komponen, jumlah, harga, link toko |
| `enclosure/` | Desain casing (STL/STEP buat 3D print) |
| `wiring/` | Diagram kabel, foto rangkaian breadboard |

## Aturan

- Tiap revisi PCB dikasih versi (`v0.1`, `v1.0`, ...) dan dicatat perubahannya.
- File backup otomatis KiCad sudah di-ignore.
- Yang nyentuh 220V wajib dicek Raden (QC).
- Penanggung jawab: Faiz, Rajib. QC: Raden.

## Lisensi

Desain hardware di folder ini pakai [CERN-OHL-P-2.0](LICENSE).
