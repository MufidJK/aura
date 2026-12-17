# Cara Kontribusi ke AURA

Panduan ini buat semua anggota tim, termasuk yang belum pernah pakai Git. Santai aja, ikutin langkahnya pelan-pelan.

## Aturan utama (wajib)

1. **Jangan push langsung ke `main`.** `main` dikunci, semua perubahan lewat Pull Request (PR).
2. **Minimal 1 orang review** sebelum PR di-merge.
3. **Jangan commit rahasia**: password WiFi, token, API key, password MQTT, dll. Repo ini publik. Detail di [SECURITY.md](SECURITY.md).
4. **Satu PR = satu urusan.** Jangan campur perubahan firmware, PCB, dan video dalam satu PR.

## Siapa pegang apa

| Folder | Penanggung jawab | Isi |
|---|---|---|
| `firmware/` | Mufid | Kode ESP32 |
| `dashboard/` | Mufid | Web/app buat kontrol dari HP |
| `hardware/` | Faiz, Rajib | Skematik, PCB, BOM, casing |
| `docs/` | Semua, QC oleh Raden | Spek, panduan, laporan QC |
| `media/` | Sultan | Logo, foto, thumbnail |

Penanggung jawab folder otomatis diminta review kalau ada PR yang ngubah foldernya (lihat `.github/CODEOWNERS`).

## Alur kerja (langkah demi langkah)

### 0. Persiapan sekali aja

```bash
git config --global user.name "Nama Kamu"
git config --global user.email "email-yang-dipakai-di-github@contoh.com"
git clone https://github.com/MufidJK/aura.git
cd aura
```

Belum biasa pakai terminal? Pakai [GitHub Desktop](https://desktop.github.com/), langkahnya sama, cuma lewat tombol.

### 1. Ambil versi terbaru dulu

```bash
git checkout main
git pull
```

### 2. Bikin branch baru

Format nama branch: `jenis/deskripsi-singkat`

| Jenis | Dipakai buat | Contoh |
|---|---|---|
| `feat/` | Fitur baru | `feat/baca-sensor-mmwave` |
| `fix/` | Benerin bug | `fix/ir-ac-nggak-nyala` |
| `hw/` | Perubahan hardware | `hw/pcb-v1` |
| `docs/` | Dokumentasi | `docs/panduan-pemasangan` |
| `media/` | Aset media | `media/logo-bipang` |
| `chore/` | Beres-beres, config | `chore/update-gitignore` |

```bash
git checkout -b feat/baca-sensor-mmwave
```

### 3. Kerjain, lalu commit

Cek dulu apa aja yang berubah, **pastikan nggak ada file rahasia**:

```bash
git status
git diff
```

Lalu commit dengan pesan yang jelas. Kita pakai format [Conventional Commits](https://www.conventionalcommits.org/):

```
jenis(area): ringkasan singkat
```

Contoh:

```
feat(firmware): baca data presence dari LD2410C
fix(dashboard): tombol AC nggak respon di HP
docs(hardware): tambah BOM versi 1
```

```bash
git add nama-file-yang-diubah
git commit -m "feat(firmware): baca data presence dari LD2410C"
```

Hindari `git add .` kalau belum yakin isinya, biar file rahasia nggak ikut kebawa.

### 4. Push dan buka Pull Request

```bash
git push -u origin feat/baca-sensor-mmwave
```

Buka GitHub, klik **Compare & pull request**, isi template-nya, lalu minta review.

### 5. Review dan merge

- Reviewer kasih komentar atau approve.
- Kalau ada revisi, commit lagi di branch yang sama, PR otomatis ke-update.
- Setelah di-approve, merge pakai **Squash and merge**, lalu hapus branch-nya.

## Issue

Mau lapor bug, usul fitur, atau bikin tugas? Buka tab **Issues** lalu pilih template yang cocok. Kalau ngerjain sesuatu dari issue, tulis `Closes #nomor` di PR biar issue-nya otomatis ketutup.

## File besar

Git nggak cocok buat file besar. Video mentah dan foto resolusi tinggi taruh di Google Drive tim, di repo cukup link-nya atau versi kecilnya.
