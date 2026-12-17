# Keamanan

## ⚠️ Repo ini PUBLIK

Semua yang di-commit bisa dilihat siapa aja di internet, **termasuk riwayat commit lama**. Menghapus file di commit berikutnya **tidak** menghapusnya dari riwayat.

### Jangan pernah commit:

- Password WiFi (SSID boleh, password jangan)
- Username/password broker MQTT
- Token bot Telegram, API key (LLM, Supabase, dll)
- Private key, sertifikat, file `.env`
- Data pribadi anggota atau penguji (alamat rumah, nomor HP)

### Cara yang benar

Simpan rahasia di file lokal yang sudah masuk `.gitignore`, lalu commit **contohnya** aja dengan nilai palsu:

| File asli (JANGAN commit) | File contoh (boleh commit) |
|---|---|
| `firmware/.../secrets.h` | `firmware/.../secrets.example.h` |
| `dashboard/.env` | `dashboard/.env.example` |

Contoh isi `secrets.example.h`:

```cpp
#define WIFI_SSID     "nama-wifi-kamu"
#define WIFI_PASSWORD "isi-sendiri"
#define MQTT_USER     "isi-sendiri"
#define MQTT_PASSWORD "isi-sendiri"
```

Tiap anggota copy file contoh itu jadi file asli, lalu isi nilainya sendiri di laptop masing-masing.

### Sebelum commit, biasakan:

```bash
git status   # cek file apa aja yang mau masuk
git diff --staged   # cek isinya
```

## Kalau kelepasan commit rahasia

1. **Langsung ganti rahasianya** (ganti password WiFi, revoke token, bikin API key baru). Ini langkah paling penting, karena rahasia yang sudah ke-push anggap aja sudah bocor.
2. Kabarin Mufid (pemilik repo).
3. Baru setelah itu bersihin riwayatnya kalau perlu.

GitHub juga punya **secret scanning + push protection** yang bisa nahan push kalau kedeteksi token. Itu jaring pengaman, bukan pengganti kebiasaan cek sebelum commit.

## Lapor celah keamanan

Nemu celah keamanan di alat atau software AURA? Jangan buka issue publik. Laporkan lewat tab **Security > Report a vulnerability** di repo ini, atau hubungi Mufid langsung.

## Keamanan listrik

Semua bagian yang nyentuh listrik 220V wajib dicek Raden (QC) sebelum dicoba. Versi pertama alat ini dirancang jalan di 5V dan mengontrol AC lewat IR, tanpa sambungan langsung ke 220V.
