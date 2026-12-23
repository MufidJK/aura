import type { AcSource, EventDetail, Reason } from '../contract/messages.ts'
import type { DeviceEvent } from '../device/reduce.ts'
import { formatWhole } from './format.ts'

/** All UI text, in Indonesian. This is the only file with words that a user reads. */
export const text = {
  appName: 'AURA',
  login: {
    intro: 'Pantau kondisi kamar dan AC.',
    email: 'Email',
    password: 'Kata sandi AURA',
    remember: 'Ingat perangkat ini',
    submit: 'Masuk',
    busy: 'Menghubungkan',
    missing: 'Isi email dan kata sandi dulu.',
    errors: {
      refused: 'Email atau kata sandi salah. Periksa lagi, atau minta akun ke pengelola AURA.',
      unreachable:
        'Broker tidak bisa dihubungi. Cek apakah laptop dan HP ada di WiFi yang sama.',
      address:
        'Alamat broker tidak diizinkan. Buka halaman ini lewat alamat WiFi rumah, atau pakai broker dengan wss.',
    },
  },
  header: {
    logout: 'Keluar',
    online: 'Online',
    offline: 'Offline',
    checking: 'Memeriksa',
    disconnected: 'Terputus',
  },
  announce: {
    online: 'Alat online',
    offline: 'Alat offline',
    disconnected: 'Koneksi terputus',
  },
  banner: {
    reconnecting: 'Koneksi terputus, mencoba lagi.',
    unreachable: 'Broker tidak bisa dihubungi, mencoba lagi.',
    unreachableHelp: 'Cek apakah laptop dan HP ada di WiFi yang sama.',
    offline: 'Alat offline. Cek listrik dan WiFi alat.',
    noData: 'Belum ada data sejak halaman dibuka.',
  },
  readings: {
    temperature: 'Suhu kamar',
    humidity: 'Kelembapan',
    light: 'Cahaya',
    outlet: 'Udara keluar AC',
    waiting: 'Menunggu data dari alat, paling lama 30 detik',
    waitingTooLong: 'Belum ada data dari alat. Cek apakah alat menyala.',
    noValue: 'Belum ada data',
    sensorError: 'Sensor bermasalah',
    lastData: (time: string) => `Data terakhir ${time}`,
  },
  presence: {
    waiting: 'Menunggu data radar',
    occupied: 'Ada orang',
    leaving: 'Tidak ada orang terdeteksi, menunggu',
    empty: 'Kamar kosong',
    unknown: 'Keberadaan orang belum diketahui',
    moving: 'Bergerak',
    still: 'Diam',
    fromDevice: (distance: string) => `${distance} dari alat`,
    device: 'Alat',
  },
  ac: {
    waiting: 'Menunggu status AC',
    on: 'AC menyala',
    off: 'AC mati',
    unknown: 'Status AC belum diketahui',
    /** The change was not seen, only a later message about it. */
    before: (time: string) => `sebelum ${time}`,
    notConfirmed: 'Status dari perintah terakhir, belum dipastikan sensor.',
    lastKnown: 'Status terakhir yang diketahui.',
    wait: (time: string) => `Bisa dinyalakan ${time} lagi`,
    waitReason: 'Jeda 3 menit untuk melindungi kompresor AC.',
  },
  events: {
    title: 'Kejadian terakhir',
    empty: 'Belum ada kejadian sejak halaman dibuka.',
  },
}

const SOURCES: Record<AcSource, string> = {
  app: 'lewat aplikasi',
  local: 'lewat konsol alat',
  button: 'lewat tombol di alat',
  automation: 'otomatis',
  schedule: 'lewat jadwal',
  remote: 'lewat remote AC',
}

export function acChangeText(power: 'on' | 'off', source: AcSource): string {
  return `${power === 'on' ? 'Dinyalakan' : 'Dimatikan'} ${SOURCES[source]}`
}

const REASON_TEXT: Record<Reason, string> = {
  compressor_wait: 'jeda 3 menit untuk kompresor belum selesai',
  too_fast: 'terlalu cepat setelah perintah sebelumnya',
  no_code: 'kode remote AC belum direkam di alat',
  boot_grace: 'alat baru saja menyala',
  presence_unknown: 'keberadaan orang belum diketahui',
  presence_degraded: 'radar hanya bekerja sebagian',
  sensor_error: 'radar bermasalah',
  off_code_not_real: 'kode mati AC tidak bisa dipastikan',
  automation_on: 'mode otomatis tidak boleh menyalakan AC',
  unsupported: 'belum didukung alat ini',
  invalid: 'isi perintah tidak benar',
}

const SENSORS: Record<string, string> = {
  room: 'Sensor suhu',
  light: 'Sensor cahaya',
  radar: 'Radar',
  clock: 'Jam alat',
}

// Object.hasOwn, because the words come from a message: "constructor" is not a reason.
function lookUp(words: Record<string, string>, key: string | null | undefined, other: string): string {
  return key && Object.hasOwn(words, key) ? words[key]! : other
}

export function eventText(type: DeviceEvent['type'], detail: EventDetail): string {
  switch (type) {
    case 'boot':
      return 'Alat menyala'
    case 'auto_off':
      return detail.empty_for_s === undefined
        ? 'AC dimatikan otomatis, kamar kosong'
        : `AC dimatikan otomatis, kamar kosong ${formatWhole(detail.empty_for_s / 60)} menit`
    case 'schedule_run':
      return 'Jadwal dijalankan'
    case 'remote_seen':
      if (detail.power === 'on') return 'AC dinyalakan lewat remote AC'
      if (detail.power === 'off') return 'AC dimatikan lewat remote AC'
      return 'Remote AC dipakai'
    case 'cmd_refused':
      return `Perintah AC ditolak: ${lookUp(REASON_TEXT, detail.reason, 'alasannya belum dikenal')}`
    case 'sensor_error':
      return `${lookUp(SENSORS, detail.sensor, 'Sensor')} bermasalah`
    case 'sensor_ok':
      return `${lookUp(SENSORS, detail.sensor, 'Sensor')} normal lagi`
    case 'ac_on_room_empty':
      return 'AC masih menyala, kamar kosong'
    case 'room_too_hot':
      return 'Kamar terlalu panas'
    case 'unknown':
      return 'Kejadian yang belum dikenal'
  }
}
