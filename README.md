# AURA

**Ambient Usage & Room Assistant**

Alat IoT buat **monitoring ruangan pakai radar mmWave** + **kontrol AC lewat inframerah (IR)**, bisa dipantau dan dikendalikan dari HP, lewat internet maupun WiFi lokal.

Sebuah project dari **BIPANG Project Collab**.

![status](https://img.shields.io/badge/status-tahap%20awal-orange)
![license code](https://img.shields.io/badge/kode-MIT-blue)
![license hardware](https://img.shields.io/badge/hardware-CERN--OHL--P--2.0-green)
![license docs](https://img.shields.io/badge/dokumen%20%26%20media-CC%20BY%204.0-lightgrey)

## Kenapa namanya AURA?

**AURA = Ambient Usage & Room Assistant**

- **Ambient**: alat ini "ngerasain" suasana ruangan secara diam-diam lewat sensor, tanpa perlu disuruh dulu. Konsep ini dikenal sebagai *ambient intelligence*, arah smart home zaman sekarang.
- **Usage**: memahami pola pemakaian ruangan, misalnya kapan ada orang, kapan kosong, kapan penghuninya kemungkinan tidur.
- **Room Assistant**: bukan sekadar sensor, tapi asisten yang ikut ngurus kenyamanan ruangan, contohnya ngatur AC.

Kata "aura" sendiri artinya suasana yang terasa dari sebuah tempat. Pas, karena AURA "merasakan" ruangan **tanpa kamera**, cukup dari sinyal radar.

## BIPANG Project Collab

**BIPANG = Building Innovative Projects And Next-gen Gadgets**

BIPANG adalah nama tim kolaborasi kita, 5 orang dengan latar beda (software, elektronika, QC, dokumentasi) yang bareng-bareng bikin alat yang layak pakai dan standar industri. **AURA** adalah project pertama BIPANG.

## Ini project apa?

AURA dibikin biar ruangan "ngerti" penghuninya. Idenya:

- **Tahu ada orang atau nggak di ruangan** pakai sensor radar mmWave. Nggak pakai kamera, jadi privasi tetap aman.
- **Ngatur AC otomatis** lewat sinyal IR, kayak remot biasa. Misalnya AC mati sendiri kalau ruangan kosong.
- **Bisa dikontrol dari HP**, lewat internet maupun WiFi rumah.
- **Tetap jalan walau internet mati.** Otomatisasi dasar jalan di alatnya sendiri.

Target versi pertama: prototipe yang rapi, aman, dan gampang dipahami orang awam. Belum produk bersertifikat.

## Status

🚧 **Tahap awal.** Konsep sudah dipilih, spek dan desain sistem lagi disusun. Belum ada kode atau skematik final.

Target: prototipe jadi sebelum **5 Januari 2027**.

## Tim

| Nama | Peran |
|---|---|
| Mufid (Jeka) | Software: firmware, backend, dashboard, kontrol jarak jauh |
| Faiz | Desain device, PCB, jalur kabel, perakitan |
| Raden | QC, audit kelayakan, dan safety |
| Rajib | Elektrik dan teknisi |
| Sultan | Dokumentasi dan video (IG, TikTok, YouTube) |

## Struktur repo

```
.
├── firmware/    Kode yang jalan di mikrokontroler (ESP32)
├── dashboard/   Aplikasi/web buat pantau dan kontrol dari HP
├── hardware/    Skematik, PCB, BOM, desain casing
├── docs/        Spek, catatan desain, panduan pemakaian, hasil QC
├── media/       Foto, logo, thumbnail, aset video (file kecil aja)
└── .github/     Template issue/PR dan aturan review
```

Tiap folder punya README sendiri yang jelasin isinya.

## Mau ikut ngerjain?

Baca dulu [CONTRIBUTING.md](CONTRIBUTING.md). Singkatnya:

1. Jangan pernah push langsung ke `main`. Bikin branch, lalu buka Pull Request.
2. Minimal 1 orang review sebelum di-merge.
3. **Jangan pernah commit password WiFi, token, API key, atau rahasia apa pun.** Repo ini publik, semua orang bisa lihat. Baca [SECURITY.md](SECURITY.md).

## Lisensi

Repo AURA pakai lisensi berbeda sesuai jenis isinya:

| Isi | Lisensi | File |
|---|---|---|
| Kode (`firmware/`, `dashboard/`, dll) | MIT | [LICENSE](LICENSE) |
| Desain hardware (`hardware/`) | CERN-OHL-P-2.0 | [hardware/LICENSE](hardware/LICENSE) |
| Dokumen dan media (`docs/`, `media/`) | CC BY 4.0 | [docs/LICENSE](docs/LICENSE), [media/LICENSE](media/LICENSE) |

Artinya: siapa pun boleh pakai, ubah, dan bagikan ulang, asal mencantumkan kredit ke Tim BIPANG Project Collab.

## ⚠️ Catatan keamanan listrik

Alat ini dirancang jalan di **5V (USB)**. AC dikontrol lewat sinyal IR, bukan disambung langsung ke listrik 220V. Kalau ada bagian yang nyentuh 220V, wajib dicek Raden (QC) dulu sebelum dicoba.
