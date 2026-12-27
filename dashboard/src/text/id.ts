import type { AcSource, EventDetail, Reason, UpdateStatus } from '../contract/messages.ts'
import type { Power } from '../contract/outgoing.ts'
import { SUCCESS_SHOWN_MS, type AcCommand } from '../device/control.ts'
import type { DeviceEvent, DeviceState } from '../device/reduce.ts'
import { deviceOnline } from '../device/selectors.ts'
import type { SettingsChange } from '../device/settings.ts'
import { FIRST_MINUTE, SESSIONS_TO_LEARN } from '../forecast/view.ts'
import { ZONE_CM, type RadarKind, type ZoneHit } from '../radar/types.ts'
import { lockedSeconds, type UpdateRequest } from '../update/request.ts'
import { formatCountdown, formatMetres, formatShortMetres, formatTemperature, formatWhole } from './format.ts'

/** A limit of 0 means that the radar does not use this zone, and null that nobody knows it. */
export function zoneText(zone: number, energy: number, limit: number | null): string {
  const value = `Zona ${zone}: energi ${energy}`
  if (limit === null) return value
  return `${value}, ${limit > 0 ? `batas ${limit}` : 'tidak dipakai'}`
}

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
    radar: 'Radar',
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
    waiting: 'Menunggu data dari alat, paling lama 15 detik',
    waitingTooLong: 'Belum ada data dari alat. Cek apakah alat menyala.',
    noValue: 'Belum ada data',
    sensorError: 'Sensor bermasalah',
    lastData: (time: string) => `Data terakhir ${time}`,
  },
  forecast: {
    title: 'Perkiraan 30 menit lagi',
    about: (celsius: number) => `Sekitar ${formatTemperature(celsius)} °C`,
    range: (low: number, high: number) =>
      `Kisaran ${formatTemperature(low)} sampai ${formatTemperature(high)} °C`,
    learning: (sessions: number) =>
      `AURA masih belajar kamar ini, baru ${sessions} dari ${SESSIONS_TO_LEARN} sesi AC.`,
    early: `Muncul ${FIRST_MINUTE} menit setelah AC menyala.`,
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
  radar: {
    title: 'Radar',
    live: 'Diperbarui tiap detik',
    paused: (time: string) => `Dijeda pukul ${time}`,
    pause: 'Jeda',
    resume: 'Lanjutkan',
    states: {
      old_firmware: {
        title: 'Alat perlu diperbarui',
        help: 'Firmware di alat belum bisa mengirim data radar. Perbarui firmware lewat kabel USB.',
      },
      waiting: {
        title: 'Menunggu data radar',
        help: 'Data muncul dalam beberapa detik kalau alat online.',
      },
      radar_error: {
        title: 'Radar bermasalah',
        help: 'Alat tidak menerima data dari radar. Cek kabel dan daya 5V radar.',
      },
      no_energies: {
        title: 'Energi per zona belum ada',
        help: 'Jarak dan cahaya tetap asli. Cabut listrik alat, tunggu 5 detik, lalu colok lagi.',
      },
    },
    distance: {
      title: 'Jarak dari alat',
      metres: 'm',
      nothing: 'Tidak terdeteksi',
      yes: 'ya',
      no: 'tidak',
    },
    kinds: { still: 'Diam', moving: 'Bergerak', empty: 'Kosong' },
    seconds: { title: 'Sejak halaman dibuka', unit: 'menit:detik' },
    zones: {
      move: 'Gerakan per zona',
      still: 'Orang diam per zona',
      near: 'Dekat alat',
      far: '6 m',
      energy: 'Energi',
      limit: 'Batas',
      detected: 'Terdeteksi',
    },
    strongest: (zone: number, energy: number, limit: number | null) =>
      zoneText(zone, energy, limit).replace('Zona', 'Terkuat di zona'),
    times: {
      distance: 'Jarak (meter)',
      lux: 'Cahaya (lux)',
      start: '2 menit lalu',
      end: 'Sekarang',
      now: (value: string) => `Sekarang: ${value}`,
      at: (time: string, value: string) => `${time}: ${value}`,
      /** The value of a moment in which the sensor gave nothing. */
      unknown: 'belum ada data',
      /** The value now, and the highest one of the 2 minutes. */
      highest: (value: string, max: string) => `${value}, tertinggi: ${max}`,
      /** For a screen reader, which cannot see the line. */
      range: (min: string, max: string) => `2 menit terakhir: paling kecil ${min}, paling besar ${max}`,
    },
    log: {
      title: 'Catatan radar',
      help: 'Tiap baris: zona, energi, lalu batasnya dalam kurung.',
    },
    setup: {
      title: 'Setelan radar',
      farthest: 'Zona terjauh, gerak dan diam',
      timeout: 'Jeda sebelum dianggap kosong',
      timeoutValue: (seconds: number) => `${formatWhole(seconds)} detik`,
      zoneLength: 'Panjang 1 zona',
      zoneLengthValue: '0,75 m',
      help: 'Cuma ditampilkan. Mengubahnya lewat aplikasi HLKRadarTool.',
    },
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
    update: {
      title: 'Update firmware',
      checking: 'Memeriksa versi baru',
      failed: 'Versi baru tidak bisa dicek. Cek koneksi internet, lalu coba lagi.',
      checkAgain: 'Cek lagi',
      none: 'Belum ada versi baru.',
      available: (version: string) => `Versi ${version} tersedia.`,
      password: 'Kata sandi update',
      missing: 'Isi kata sandi update dulu.',
      start: (version: string) => `Pasang versi ${version}`,
      sending: 'Mengirim',
      restart: 'Alat akan restart sendiri. Setelah itu status AC belum diketahui sampai ada perintah baru.',
      acOn: 'Matikan AC dulu. Alat tidak mau update selama AC menyala.',
      offline: 'Update bisa dimulai kalau alat online.',
      notSecure: 'Untuk update, buka AURA lewat alamat https atau aplikasi Android.',
      downloading: (version: string, percent: number) =>
        `Mengunduh versi ${version}, ${formatWhole(percent)}%. Alat tetap bekerja.`,
      restarting: (version: string) => `Alat restart untuk memasang versi ${version}.`,
      trial: (version: string) =>
        `Versi ${version} dicoba selama 5 menit. Kalau bermasalah, alat kembali ke versi sebelumnya.`,
      installed: (version: string) => `Versi ${version} terpasang.`,
      notInstalled: (version: string, reason: string) =>
        `Versi ${version} tidak jadi dipasang: ${reason}. Alat memakai versi sebelumnya.`,
      notSent: 'Update tidak dimulai karena koneksi terputus.',
      noAnswer: 'Alat belum menjawab. Tunggu sebentar sebelum mencoba lagi, karena update mungkin sudah dimulai.',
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
  update_locked: 'kata sandi update salah 5 kali',
  wrong_password: 'kata sandi update salah',
  update_running: 'update lain sedang berjalan',
  update_trial: 'versi sekarang masih dalam masa percobaan',
  not_newer: 'versinya tidak lebih baru',
  failed_before: 'versi ini atau yang lebih baru pernah gagal di alat, jadi tunggu versi berikutnya',
  ac_on: 'AC masih menyala',
  ir_busy: 'alat sedang mengirim atau merekam kode remote',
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

const UPDATE_REASONS: readonly string[] = [
  'update_locked',
  'wrong_password',
  'update_running',
  'update_trial',
  'not_newer',
  'failed_before',
  'ac_on',
  'ir_busy',
] satisfies Reason[]

/** Why a new version is not used (SCHEMA section 3.8). */
const UPDATE_FAILURES: Record<string, string> = {
  download: 'unduhan gagal',
  signature: 'tanda tangan filenya tidak cocok',
  no_connection: 'versi itu tidak bisa terhubung',
  sensor_error: 'ada sensor yang bermasalah',
  crash: 'alat restart sendiri',
  power_cut: 'listrik alat terputus',
}

/** What the device says about an update, or null when it never had one. */
export function updateProgressText(update: UpdateStatus | null): string | null {
  const words = text.settings.update
  switch (update?.state) {
    case 'downloading':
      return words.downloading(update.version, update.progress_pct)
    case 'restarting':
      return words.restarting(update.version)
    case 'trial':
      return words.trial(update.version)
    case 'idle': {
      const { last } = update
      if (last === null) return null
      if (last.ok) return words.installed(last.version)
      return words.notInstalled(last.version, lookUp(UPDATE_FAILURES, last.reason, 'alasannya belum dikenal'))
    }
    default:
      return null
  }
}

/** The line under the button, or null. */
export function updateAnswerText(request: UpdateRequest | null, now: number): string | null {
  switch (request?.phase) {
    case 'refused': {
      const wait = lockedSeconds(request, now)
      const time = wait > 0 ? ` Coba lagi dalam ${formatCountdown(wait)}.` : ''
      return `Update ditolak: ${reasonText(request.reason)}.${time}`
    }
    case 'unknown':
      return text.settings.update.noAnswer
    case 'not_sent':
      return text.settings.update.notSent
    default:
      return null
  }
}

/** For the live region: without the countdown and the percentage, which would be read all the time. */
export function updateAnnouncement(request: UpdateRequest | null, update: UpdateStatus | null): string | null {
  const answer = updateAnswerText(request, Infinity)
  if (answer !== null) return answer
  return update === null || update.state === 'downloading' || update.state === 'idle' ? null : updateProgressText(update)
}

function refusedEventText({ reason, source, id }: EventDetail): string {
  if (reason && UPDATE_REASONS.includes(reason)) return `Update ditolak: ${reasonText(reason)}`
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

const hitsText = (name: string, hits: readonly ZoneHit[]): string =>
  `${name} ${hits.map(({ zone, energy, limit }) => `${zone}: ${energy} (${limit})`).join(', ')}`

/** The second line of an entry in the radar log. Somebody can be there without a zone above its limit. */
export function radarLogText(kind: RadarKind, move: readonly ZoneHit[], still: readonly ZoneHit[]): string {
  const parts = [
    move.length > 0 ? hitsText('Gerak', move) : null,
    still.length > 0 ? hitsText('Diam', still) : null,
  ].filter((part) => part !== null)
  if (parts.length > 0) return parts.join('. ')
  return kind === 'empty' ? 'Tidak ada yang terdeteksi' : text.radar.kinds[kind]
}

const farthestText = (zone: number): string => `${zone} (${formatShortMetres(zone * ZONE_CM)})`

/** The farthest zone for moving and for still. */
export const farthestZoneText = (move: number, still: number): string =>
  move === still ? farthestText(move) : `${farthestText(move)} dan ${farthestText(still)}`

/** A distance in a chart or in the log. */
export const radarDistanceText = (centimetres: number | null): string =>
  centimetres === null ? 'tidak ada yang terdeteksi' : `${formatMetres(centimetres)} m`

/** Without a value, the light sensor did not answer. That is not the same as darkness. */
export const luxText = (lux: number | null): string => (lux === null ? text.radar.times.unknown : `${formatWhole(lux)} lux`)
