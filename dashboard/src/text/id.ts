import type { Condition, FailureCode } from '../ask/contract.ts'
import type { AcSource, Reason } from '../contract/messages.ts'
import type { Power } from '../contract/outgoing.ts'
import { FIRST_MINUTE, SESSIONS_TO_LEARN } from '../forecast/view.ts'
import { formatTemperature, formatWhole } from './format.ts'

const AC_SOURCES: Record<AcSource, string> = {
  app: 'lewat aplikasi',
  local: 'lewat konsol alat',
  button: 'lewat tombol di alat',
  automation: 'otomatis',
  schedule: 'lewat jadwal',
  remote: 'lewat remote AC',
}

const REASONS: Record<Reason, string> = {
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

/** Why a new version is not used (SCHEMA section 3.8). */
const UPDATE_FAILURES: Record<string, string> = {
  download: 'unduhan gagal',
  signature: 'tanda tangan filenya tidak cocok',
  no_connection: 'versi itu tidak bisa terhubung',
  sensor_error: 'ada sensor yang bermasalah',
  crash: 'alat restart sendiri',
  power_cut: 'listrik alat terputus',
}

const CONDITIONS: Record<Condition, string> = {
  clear: 'cerah',
  partly_cloudy: 'cerah berawan',
  cloudy: 'berawan',
  fog: 'berkabut',
  drizzle: 'mungkin gerimis',
  rain: 'mungkin hujan',
  heavy_rain: 'mungkin hujan deras',
  snow: 'salju',
  storm: 'mungkin badai petir',
  unknown: 'cuaca tidak dikenal',
}

const SENSORS: Record<string, string> = {
  room: 'Sensor suhu',
  light: 'Sensor cahaya',
  radar: 'Radar',
  clock: 'Jam alat',
}

/**
 * All Indonesian words that a user reads. en.ts has the same ones in English, and TypeScript refuses
 * a missing or an extra one there. Only words and sentences here: the logic is in text.ts.
 */
export const id = {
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
    ask: 'Tanya',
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
    change: (power: Power, source: AcSource) =>
      `${power === 'on' ? 'Dinyalakan' : 'Dimatikan'} ${AC_SOURCES[source]}`,
    refused: (power: Power, reason: string) =>
      `AC belum ${power === 'on' ? 'dinyalakan' : 'dimatikan'}: ${reason}.`,
    learnCode: 'Rekam kode remote di alat dulu.',
    tryAgain: (time: string) => `Coba lagi dalam ${time}.`,
  },
  /** Why the device refused something. */
  reasons: REASONS,
  unknownReason: 'alasannya belum dikenal',
  events: {
    title: 'Kejadian terakhir',
    empty: 'Belum ada kejadian sejak halaman dibuka.',
    boot: 'Alat menyala',
    autoOff: 'AC dimatikan otomatis, kamar kosong',
    autoOffAfter: (minutes: string) => `AC dimatikan otomatis, kamar kosong ${minutes} menit`,
    /** `how` is one of `sources`, or empty when nobody knows. */
    acChanged: (power: Power, how: string) => `AC ${power === 'on' ? 'dinyalakan' : 'dimatikan'} ${how}`.trim(),
    sources: AC_SOURCES,
    scheduleRun: 'Jadwal dijalankan',
    remoteOn: 'AC dinyalakan lewat remote AC',
    remoteOff: 'AC dimatikan lewat remote AC',
    remoteUsed: 'Remote AC dipakai',
    updateRefused: (reason: string) => `Update ditolak: ${reason}`,
    autoRefused: (reason: string) => `AC tidak dimatikan otomatis: ${reason}`,
    settingRefused: (reason: string) => `Setelan ditolak: ${reason}`,
    commandRefused: (reason: string) => `Perintah AC ditolak: ${reason}`,
    sensors: SENSORS,
    otherSensor: 'Sensor',
    sensorBroken: (sensor: string) => `${sensor} bermasalah`,
    sensorFine: (sensor: string) => `${sensor} normal lagi`,
    acOnRoomEmpty: 'AC masih menyala, kamar kosong',
    roomTooHot: 'Kamar terlalu panas',
    unknown: 'Kejadian yang belum dikenal',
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
    zone: {
      name: (zone: number) => `Zona ${zone}`,
      strongest: (zone: number) => `Terkuat di zona ${zone}`,
      energy: (energy: number) => `energi ${energy}`,
      limit: (limit: number) => `batas ${limit}`,
      unused: 'tidak dipakai',
    },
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
      /** A distance in a moment without one. */
      noDistance: 'tidak ada yang terdeteksi',
    },
    log: {
      title: 'Catatan radar',
      help: 'Tiap baris: zona, energi, lalu batasnya dalam kurung.',
      move: 'Gerak',
      still: 'Diam',
      nothing: 'Tidak ada yang terdeteksi',
    },
    setup: {
      title: 'Setelan radar',
      farthest: 'Zona terjauh, gerak dan diam',
      farthestBoth: (move: string, still: string) => `${move} dan ${still}`,
      timeout: 'Jeda sebelum dianggap kosong',
      timeoutValue: (seconds: number) => `${formatWhole(seconds)} detik`,
      zoneLength: 'Panjang 1 zona',
      zoneLengthValue: '0,75 m',
      help: 'Cuma ditampilkan. Mengubahnya lewat aplikasi HLKRadarTool.',
    },
  },
  ask: {
    title: 'Tanya',
    intro: 'Tanya soal kamar, AC, perkiraan suhu, atau cuaca di luar. Jawabannya pendek.',
    privacy:
      'Pertanyaan dikirim ke Google atau Groq, dan Google boleh memakainya untuk memperbaiki produknya. Jangan tulis data pribadi.',
    code: 'Kode tim',
    codeHelp: 'Minta ke pengelola AURA.',
    codeMissing: 'Isi kode tim dulu.',
    saveCode: 'Simpan kode',
    needsOnline: 'Tanya perlu halaman online atau aplikasi Android.',
    needsOnlineHelp: 'Buka AURA lewat alamat https atau aplikasi di HP.',
    chat: 'Percakapan',
    you: 'Kamu',
    answer: 'Jawaban',
    dataUsed: 'Data yang dipakai',
    facts: {
      temperature: 'Suhu kamar',
      humidity: 'Kelembapan',
      ac: 'AC',
      forecast: '30 menit lagi',
      outside: 'Di luar',
    },
    acState: { on: 'Menyala', off: 'Mati', unknown: 'Belum diketahui' } satisfies Record<Power | 'unknown', string>,
    forecast: { learning: 'Masih belajar', early: 'Sebentar lagi', none: 'Belum ada' },
    noValue: 'Belum ada data',
    noForecast: 'Belum ada perkiraan',
    noWeather: 'Cuaca belum diketahui',
    short: { old: 'Data lama', offline: 'Alat offline', waiting: 'Menunggu data' },
    leftOut: {
      old: 'Data sudah lama, jadi angkanya tidak dikirim.',
      offline: 'Alat offline, jadi angkanya tidak dikirim.',
      waiting: 'Belum ada data dari alat.',
    },
    conditions: CONDITIONS,
    // A weather model calculates it, so it is not said like a measurement.
    aboutOutside: (celsius: number) => `sekitar ${formatWhole(celsius)} °C`,
    weatherSource: 'Perkiraan cuaca dari Open-Meteo',
    examplesTitle: 'Contoh pertanyaan',
    examples: {
      now: 'Kamar sekarang gimana?',
      later: '30 menit lagi seadem apa?',
      outside: 'Di luar panas gak?',
    },
    field: 'Pertanyaan',
    placeholder: 'Tanya soal kamar atau cuaca',
    send: 'Kirim',
    busy: 'Mencari jawaban',
    note: 'Dijawab Gemini atau Groq, bisa salah. Jangan tulis data pribadi.',
    guards: {
      number_guard: 'Angka di jawaban tidak cocok dengan data, jadi tidak ditampilkan. Ini data kamar sekarang.',
      action_guard: 'Tanya tidak bisa menyalakan atau mematikan AC. Pakai tombol di halaman Kamar.',
      leak_guard: 'Pertanyaan itu tidak bisa dijawab. Tanya soal kamar, AC, atau cuaca.',
    },
    notices: {
      code: 'Kode tim salah. Masukkan lagi.',
      limit: 'Lagi ramai, coba lagi sebentar.',
      day_limit: 'Jatah tanya hari ini habis, coba lagi besok.',
      off: 'Tanya belum aktif di server. Hubungi pengelola AURA.',
      failed: 'Belum bisa menjawab. Coba lagi sebentar.',
      invalid: 'Pertanyaan tidak terkirim. Muat ulang halaman, lalu coba lagi.',
    } satisfies Record<FailureCode, string>,
  },
  duration: {
    hours: (hours: number) => `${hours} jam`,
    minutes: (minutes: number) => `${minutes} menit`,
    seconds: (seconds: number) => `${seconds} detik`,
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
    language: {
      title: 'Bahasa',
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
      failures: UPDATE_FAILURES,
      refused: (reason: string) => `Update ditolak: ${reason}.`,
      notSent: 'Update tidak dimulai karena koneksi terputus.',
      noAnswer: 'Alat belum menjawab. Tunggu sebentar sebelum mencoba lagi, karena update mungkin sudah dimulai.',
    },
    account: {
      title: 'Akun',
      logout: 'Keluar',
    },
  },
}

export type Words = typeof id
