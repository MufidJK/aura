# AURA Dashboard: Visual Design

| | |
|---|---|
| Status | **Proposed.** Mockups shown to the team on 22 December 2026. The Radar page was approved on 23 December 2026. |
| Owner | Mufid |
| Behaviour | [docs/design/DASHBOARD.md](../docs/design/DASHBOARD.md) |

This file holds the design direction: colors, type, layout, states, and words. It is data for the person or agent who builds the UI. What the parts do is in DASHBOARD.md.

## 1. Direction

**A quiet instrument for one room.** People open it for a few seconds, often in bed and in the dark, to answer two questions: *how is my room?* and *is the AC on?* The number they came for is the largest thing on the screen. The one thing they can do, the AC button, is the only raised surface.

**The part that belongs only to AURA: the distance line.** The radar knows how far away a person is. The dashboard draws that as a line from the device to 6 m with a dot where the person is. No camera, and it is visible that there is no camera.

| Dial (1 to 3) | Value | Why |
|---|---|---|
| Energy | 1 | Used at night, must not shout. |
| Rhythm | 2 | One huge number, then calm rows. Not a grid of equal cards. |
| Motion | 1 | Only the dot moves, and state changes fade in 150 ms. |

## 2. Color

One accent, petrol, from the cool side of the thing AURA controls. Amber only means "wait", red only means "broken or offline". Color never carries a meaning alone: there is always a word or an icon with it.

The theme follows the system setting, until somebody chooses "Terang" (light) or "Gelap" (dark) under Pengaturan > Tampilan. The choice is for that browser only and stays after a logout. The page never starts in the wrong theme. Each token exists once, as `light-dark(light, dark)`, so the two themes cannot drift apart.

| Token | Light | Dark | Use |
|---|---|---|---|
| `background` | `#E9EFF0` | `#0D191D` | Page |
| `surface` | `#FBFDFD` | `#15262B` | AC panel, login form, inputs |
| `foreground` | `#12262B` | `#E7F0F1` | Text and numbers |
| `muted-foreground` | `#4C6167` | `#9FB4B9` | Labels, last known values, limits in a chart |
| `border` | `#C3D0D3` | `#2B4148` | Lines between sections (decoration only) |
| `control` | `#6F858B` | `#6D878E` | Outline of buttons, inputs, the box on the Radar page, and the distance line |
| `primary` | `#0B5E66` | `#7CCFD4` | Main button, dot, lines in a chart, online, active tab |
| `on-primary` | `#FFFFFF` | `#06252A` | Text on `primary` |
| `warning` / `warning-surface` | `#8A4B00` / `#FBEBD3` | `#F2B45C` / `#33260F` | Compressor wait, sensor error |
| `danger` / `danger-surface` | `#A3231B` / `#FBE3E0` | `#FF9C93` / `#3A1917` | Offline, login refused |

Contrast was calculated for both themes: every text pair above is at least 5.6:1 (WCAG AA needs 4.5:1), and `control` is at least 3.3:1 on both backgrounds (AA needs 3:1).

## 3. Type

**Plus Jakarta Sans** (variable, OFL-1.1), from `@fontsource-variable/plus-jakarta-sans`, served from our own files. It was drawn for the city of Jakarta, its wide open digits stay readable from a distance, and one family is enough.

| Role | Phone | Laptop (from 900 px) | Weight |
|---|---|---|---|
| Temperature | 76 px, line height 1, letter spacing -0.045em | 132 px | 650 |
| Other readings | 24 px | 32 px | 650 |
| Distance on Radar | 52 px, letter spacing -0.04em | 52 px | 650 |
| Page titles "Radar" and "Pengaturan" | 24 px | 24 px | 700 |
| AC state | 20 px | 20 px | 700 |
| Section title | 18 px | 18 px | 700 |
| Text and labels | 14 px minimum | 14 px | 500 |
| Button | 16 px | 16 px | 650 |

All numbers use `font-variant-numeric: tabular-nums`, so a countdown does not shake. Inputs use at least 16 px, so iPhones do not zoom in.

## 4. Layout

Phone (one column, 20 px side margin):

```text
AURA  aura-01                 Online
------------------------------------
Suhu kamar
29,5 °C
Kelembapan        Cahaya
78%               120 lux
+----------------------------------+
| AC mati                          |
| Dimatikan lewat remote AC, 09.52 |
| [          Nyalakan AC         ] |
+----------------------------------+
------------------------------------
Ada orang
Diam, 1,8 m dari alat
|-----|--o--|-----|-----|-----|----|
Alat       2 m         4 m       6 m
------------------------------------
Kejadian terakhir
09.52  AC dimatikan lewat remote AC
------------------------------------
  (icon)       (icon)       (icon)
  Kamar        Radar      Pengaturan
```

- **From 900 px:** two columns. Left: readings and the distance line. Right: AC panel and events. On Radar: two equal columns, filled row by row. On Pengaturan: "Alat" left, the rest right. The navigation moves into the header.
- Sections are separated by a line and space. **Only the AC panel is a card.** No card inside a card, no icon in a tinted box.
- Radius: 18 px for the AC panel, 12 px for buttons, inputs, and banners. No shadow, no gradient, no glow, no blur.
- No sideways scrolling from 320 px. Keep the safe areas of phones free.
- **Navigation:** Kamar (`House`), Radar (`Radar`), and Pengaturan (`Settings`), only pages that exist. On a phone it is a bar of 60 px at the bottom, plus the safe area, and the page ends above it. In this bar the icon is **above** the word, because three words do not fit next to their icons at 320 px. In the header it is next to the word. The page you are on has bold text and a 3 px line, not only another color. The header, the banners, and the live region are the same on all pages. "Keluar" (log out) is on Pengaturan.
- **Both AC buttons** when the state is unknown: side by side, and one under the other when they do not fit.
- **Pengaturan** has no cards: sections with lines: Alat, Tampilan, Info alat, Update firmware (only when the device can update itself), and Akun. Switches are 52 x 32 px, and the list of times is the select of the browser, so a phone shows its own. The three theme choices are buttons of the same size with an icon above the word, and the icons are in one row. The chosen one has a 2 px outline in `primary`, bold text, and its icon in `primary`.
- **Radar** has no cards. First the title with the button "Jeda", then, when numbers are missing, one box that says why, over the full width, then eight sections with lines: distance, time since the page was opened, energy per zone (moving, still), the last 2 minutes (distance, light), the log, and the settings of the radar. On a phone they are one column in this order.
- There is no logo. The name is set in type. Do not invent a logo. The icon on a home screen is only the "A" of the name in Plus Jakarta Sans, white on the light `primary`, until there is a logo (`public/icon-*.png`, `public/apple-touch-icon.png`).

## 5. States

| Situation | What the screen does |
|---|---|
| Connected, first telemetry not here yet | Fixed-size placeholder for each value and "Menunggu data dari alat, paling lama 15 detik". Never `0`. |
| Live | Normal colors. |
| No telemetry for 90 s | Values in `muted-foreground`, and "Data terakhir 09.12". |
| Device offline | Red "Offline" with icon, a banner with the time of the last data, values muted, AC button off. |
| Broker connection lost | Banner "Koneksi terputus, mencoba lagi", values muted, AC button off. |
| One sensor failed | Only that value changes to "Sensor bermasalah" with a warning icon. |
| Presence unknown, or nobody is seen but the radar does not work | "Keberadaan orang belum diketahui", without the distance line. |
| Radar has no distance | The text without the distance line. |
| AC state unknown | "Status AC belum diketahui" and both buttons. |
| No AC state yet | "Menunggu status AC", no button. |
| Compressor wait | Dashed button "Bisa dinyalakan 2:14 lagi" and the reason under it. The time is only in the button. |
| Command waiting | Button shows "Mengirim", keeps its size, cannot be pressed twice. The other button is locked. |
| Command answered | One line under the button: sent (for 30 s), refused with the reason, not sent, or unknown. It goes away when the next command starts. A refusal, "not sent", and "unknown" also go away when the AC reaches the requested state. The button stays locked for 2 s after a command that worked, so a double tap is one command. |
| Setting waiting | The changed control shows the new choice, "Menyimpan" is under the title "Alat", and all three are locked until `config/current` answers. |
| Setting refused, or no answer | The controls go back to the settings in use, and the line under "Alat" says so. |
| Settings not here yet | "Menunggu setelan dari alat", no controls. |
| Cooling forecast, AC on | One row under the temperature, over the full width: "Perkiraan 30 menit lagi", the number like the other readings, and its range in `muted-foreground`. No card, no icon, no color, and never the words "AI" or "yakin". |
| Cooling forecast, no number yet | The same row with a sentence in place of the number: AURA is still learning this room, or the first 10 minutes. |
| Cooling forecast, nothing to say | No row: AC off, old data, older firmware, more than 60 minutes after the AC turned on, or no stored session of this room reaches 30 minutes further than the current minute. In the first 10 minutes, minute 10 counts, so the page never promises a number that does not come. |
| Radar: numbers are missing | A box with a 1 px `control` outline, radius 12 px, no fill, and the `Info` icon, above all numbers: a title and what to do. Not amber and not red, because the text says how serious it is. It cannot be closed. Only the first of the next four rows that fits is shown. Not connected or offline: no box, the banner says it. |
| Radar: old firmware | 5 s online without the settings of the radar, or the device refused: "Alat perlu diperbarui". |
| Radar: waiting | No data yet, or none for 5 s: "Menunggu data radar". |
| Radar: error | The device gets nothing from its radar: "Radar bermasalah". This is never shown as an empty room. |
| Radar: no energies | "Energi per zona belum ada". Distance and light are still shown. |
| Radar: live, or old | "Diperbarui tiap detik" only when the newest data is younger than 5 s and the device is online, otherwise "Data terakhir 14.18.07". Then the distance, "Bergerak", "Diam", and the energy per zone are replaced by "Belum ada data", and the distance line has no dot. The time charts keep their 2 minutes, with a grey dot and the real times instead of "Sekarang". |
| Radar detects nothing | "Tidak terdeteksi" in the place of the distance, and the distance line without a dot. Never `0,00`. A chart has a gap there, and also where no data came for more than 3 s. |
| Radar is paused | "Dijeda pukul 14.18.07", the button says "Lanjutkan", and everything that is shown stands still, also when the data gets old: the time says from when it is. |
| Locked control | Dashed outline, no fill, also when a switch is on. It stays in the tab order. |

The distance line: 0 to 6 m (`cm / 600`), and a dot beyond 6 m stays at the end. A moving person has a filled dot, a still person too; the text says which one. It is hidden from screen readers, because the text above it says the same.

**The two charts of Radar** are plain SVG with fixed heights and the width of their column. Nothing in them moves by itself except the values.

| Chart | Shows | Without color it is clear because |
|---|---|---|
| Per zone | Energy 0 to 100 in the zones 0 to 8, and the limit of each zone | The energy is a solid line and the limit is dashed. A detected zone has a big filled dot, the others a small hollow one. |
| Per time | One value in the last 2 minutes. The right end is the newest. | There is one line, with a dot at the newest value and a gap where there was none. |

The line of text under the title says the most important value in words: the strongest zone, or the value now. For light it also says the highest value of the 2 minutes, to compare it with the screen of the device. When somebody points at the chart, it says the value there, with a thin vertical line. A mouse chooses until it leaves the chart. A tapped value stays until a tap somewhere else.

## 6. Interaction

- Touch targets at least 44 x 44 px. The AC button is 52 px high and as wide as its panel.
- Visible focus: 3 px outline in `primary` with 2 px distance. Everything works with the keyboard, in reading order.
- `cursor: pointer` on controls, `not-allowed` when disabled. Hover, pressed, and disabled look different, not only in color (a disabled button has a dashed outline).
- Under `prefers-reduced-motion`, nothing moves.
- Status changes (online, offline, command result) go to one polite live region. Readings are not announced on every update, and radar values never.
- A chart is one picture for a screen reader, with all its values in the label. Scrolling and zooming with a finger on a chart still work.
- Zoom is never blocked. `<html lang="id">`, one `h1`, real `button`, `label`, and landmark elements.

## 7. Words

UI text is **Indonesian** (the only part of the repository that is not English), in one file, so English can be added later. Plain words, no exclamation marks, no em dashes, sentence case. Decimal comma and `09.41` time format through `Intl` with `id-ID`, in the time zone of the viewer.

| Say | Not |
|---|---|
| Nyalakan AC / Matikan AC | Submit, OK, ON/OFF |
| Email atau kata sandi salah | Error 5, Connection refused |
| Broker tidak bisa dihubungi. Cek apakah laptop dan HP ada di WiFi yang sama. | Network error |
| Jeda 3 menit untuk melindungi kompresor AC. | compressor_wait |
| Status dari perintah terakhir, belum dipastikan sensor. | confirmed: false |
| Perintah sudah dikirim ke AC. | AC berhasil dinyalakan (nobody knows that yet) |
| Perintah tidak dikirim karena koneksi terputus. | Gagal |
| Alat belum menjawab. Perintah mungkin tetap sampai, jadi cek AC sebelum mencoba lagi. | Timeout, Perintah tidak dikirim |
| Tersimpan di alat. Berlaku untuk semua anggota. | Sukses |
| Alat perlu diperbarui. Firmware di alat belum bisa mengirim data radar. Perbarui firmware lewat kabel USB. | Unsupported command |
| Radar bermasalah. Alat tidak menerima data dari radar. Cek kabel dan daya 5V radar. | ok: false, Tidak terdeteksi |
| Sekitar 25,2 °C. Kisaran 24,6 sampai 25,8 °C | Akan 25,2 °C, 80% yakin |
| AURA masih belajar kamar ini, baru 1 dari 3 sesi AC. | Data belum cukup |
| Tidak terdeteksi | 0,00 m |
| Orang diam per zona | Static energy per gate |

A message says what happened and what to do next.

## 8. Icons

Lucide, 20 px, next to a word, from the `lucide-react` package. Used where the shape helps to scan: connection, power, clock, warning, navigation, theme. The theme choices have `MonitorSmartphone` (Ikuti perangkat), `Sun` (Terang), and `Moon` (Gelap). In the bottom bar and in the theme choices the icon is above its word. Reason for this set: it comes with shadcn/ui and covers what we need, so there is no second icon library. No emoji as icons.

## 9. Components

shadcn/ui (Radix) for behaviour and accessibility, restyled with the tokens above. The default shadcn look (grey, thin borders, small radius everywhere) is not the AURA look.

## 10. How this was made

- `ui-ux-pro-max` was asked for a smart home dashboard. Taken: Plus Jakarta Sans, status with text and icon, time of the last update and a stale state, touch sizes. **Not taken:** glass effects, the dark slate and green palette, and the landing page sections.
- `antislop` is the filter: every visual choice above has its reason written down.
