import type { AcSource, EventDetail, Reason } from '../contract/messages.ts'
import type { Power } from '../contract/outgoing.ts'
import { SUCCESS_SHOWN_MS, type AcCommand } from '../device/control.ts'
import type { DeviceEvent, DeviceState } from '../device/reduce.ts'
import { deviceOnline } from '../device/selectors.ts'
import type { SettingsChange } from '../device/settings.ts'
import { formatCountdown, formatWhole } from './format.ts'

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
    online: 'Online',
    offline: 'Offline',
    checking: 'Memeriksa',
    disconnected: 'Terputus',
  },
  nav: {
    label: 'Halaman',
    room: 'Kamar',
    settings: 'Pengaturan',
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
    turnOn: 'Nyalakan AC',
    turnOff: 'Matikan AC',
    sending: 'Mengirim',
    accepted: 'Perintah sudah dikirim ke AC.',
    notSent: 'Perintah tidak dikirim karena koneksi terputus.',
    noAnswer:
      'Alat belum menjawab. Perintah mungkin tetap sampai, jadi cek AC sebelum mencoba lagi.',
  },
  events: {
    title: 'Kejadian terakhir',
    empty: 'Belum ada kejadian sejak halaman dibuka.',
  },
  settings: {
    title: 'Pengaturan',
    device: {
      title: 'Alat',
      emptyOff: 'Matikan AC otomatis',
      emptyOffHelp: 'Kalau tidak ada orang di kamar.',
      timeout: 'Matikan AC setelah kamar kosong selama',
      timeoutOutside: 'Lama tunggu sekarang di luar batas aplikasi. Pilih lama tunggu dulu.',
      quiet: 'Mode senyap',
      quietHelp: 'Bunyi pendek di alat dimatikan.',
      status: {
        idle: 'Berlaku untuk semua anggota.',
        saving: 'Menyimpan',
        saved: 'Tersimpan di alat. Berlaku untuk semua anggota.',
        refused: 'Setelan ditolak alat. Yang tampil adalah setelan yang dipakai alat.',
        unknown: 'Alat belum menjawab. Yang tampil adalah setelan yang dipakai alat.',
        offline: 'Setelan bisa diubah kalau alat online.',
        waiting: 'Menunggu setelan dari alat',
      },
    },
    theme: {
      title: 'Tampilan',
      scope: 'Hanya untuk perangkat ini.',
      choices: { system: 'Ikuti perangkat', light: 'Terang', dark: 'Gelap' },
    },
    info: {
      title: 'Info alat',
      name: 'Nama',
      firmware: 'Versi firmware',
      lastData: 'Data terakhir',
      unknown: 'Belum diketahui',
    },
    account: {
      title: 'Akun',
      logout: 'Keluar',
    },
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

export function acChangeText(power: Power, source: AcSource): string {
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

const reasonText = (reason: string | null | undefined): string =>
  lookUp(REASON_TEXT, reason, 'alasannya belum dikenal')

/** `retrySeconds` is 0 when there is no time to wait, or when the button already shows it. */
export function refusedText(power: Power, reason: string | null, retrySeconds: number): string {
  const refused = `AC belum ${power === 'on' ? 'dinyalakan' : 'dimatikan'}: ${reasonText(reason)}.`
  const help = reason === 'no_code' ? ' Rekam kode remote di alat dulu.' : ''
  const time = retrySeconds > 0 ? ` Coba lagi dalam ${formatCountdown(retrySeconds)}.` : ''
  return refused + help + time
}

const isRecent = (at: number, now: number) => now - at < SUCCESS_SHOWN_MS

/** The line under the AC button, or null when there is nothing to say. */
export function acAnswerText(command: AcCommand | null, now: number, retrySeconds: number): string | null {
  switch (command?.phase) {
    case 'accepted':
      return isRecent(command.at, now) ? text.ac.accepted : null
    case 'refused':
      return refusedText(command.power, command.reason, retrySeconds)
    case 'unknown':
      return text.ac.noAnswer
    case 'not_sent':
      return text.ac.notSent
    default:
      return null
  }
}

/** How the last change of a setting ended, or null. */
export function settingsOutcomeText(change: SettingsChange | null, now: number): string | null {
  const words = text.settings.device.status
  if (change === null || change.phase === 'saving') return null
  if (change.phase === 'saved') return isRecent(change.at, now) ? words.saved : null
  return words[change.phase]
}

/** The line under the title "Alat". */
export function settingsStatusText(
  change: SettingsChange | null,
  device: DeviceState,
  connected: boolean,
  now: number,
): string {
  const words = text.settings.device.status
  if (device.config === null) return words.waiting
  if (change?.phase === 'saving') return words.saving
  if (change?.phase === 'unknown') return words.unknown
  if (!connected || deviceOnline(device) !== true) return words.offline
  return settingsOutcomeText(change, now) ?? words.idle
}

function refusedEventText({ reason, source, id }: EventDetail): string {
  if (source === 'automation' && reason !== 'automation_on') {
    return `AC tidak dimatikan otomatis: ${reasonText(reason)}`
  }
  const subject = source === 'app' && id === undefined ? 'Setelan' : 'Perintah AC'
  return `${subject} ditolak: ${reasonText(reason)}`
}

export function eventText(type: DeviceEvent['type'], detail: EventDetail): string {
  switch (type) {
    case 'boot':
      return 'Alat menyala'
    case 'auto_off':
      return detail.empty_for_s === undefined
        ? 'AC dimatikan otomatis, kamar kosong'
        : `AC dimatikan otomatis, kamar kosong ${formatWhole(detail.empty_for_s / 60)} menit`
    case 'ac_changed': {
      const power = detail.power === 'on' ? 'dinyalakan' : 'dimatikan'
      return `AC ${power} ${lookUp(SOURCES, detail.source, '')}`.trim()
    }
    case 'schedule_run':
      return 'Jadwal dijalankan'
    case 'remote_seen':
      if (detail.power === 'on') return 'AC dinyalakan lewat remote AC'
      if (detail.power === 'off') return 'AC dimatikan lewat remote AC'
      return 'Remote AC dipakai'
    case 'cmd_refused':
      return refusedEventText(detail)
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
