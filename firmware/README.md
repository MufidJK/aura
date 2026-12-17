# firmware/

Kode yang jalan di mikrokontroler alat AURA (rencana: ESP32, bisa ditambah STM32 sebagai co-processor sensor).

> 🚧 Belum ada kode. Struktur detail menyusul setelah spek software fix.

## Aturan

- Rahasia (password WiFi, kredensial MQTT) taruh di `secrets.h` yang **tidak di-commit**. Yang di-commit cuma `secrets.example.h` berisi nilai palsu. Lihat [SECURITY.md](../SECURITY.md).
- File hasil build (`.pio/`, `build/`, `*.bin`) sudah di-ignore, jangan di-commit.
- Penanggung jawab: Mufid.
