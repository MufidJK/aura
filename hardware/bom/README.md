# hardware/bom/

Bill of Materials (BOM) for AURA version 1.

## What is a BOM?

A BOM is the list of every part needed to build the device: what the part is, how many we need, what it costs, who sells it, and whether we already have it. AURA keeps one so that we can track our spending, make sure nothing is forgotten before assembly, and let other people rebuild the device later. This first version is the real purchase list as of 18 December 2026.

## How to read `bom-v1.csv`

The file is [bom-v1.csv](bom-v1.csv). It is a plain CSV file (UTF-8, comma-separated) that opens in Excel or Google Sheets. In Excel, use *Data > From Text/CSV* and choose UTF-8 so that symbols such as Ω and µ show correctly. There is one row per line item.

| Column | Meaning |
|---|---|
| `id` | Unique ID. The letter is the category: A Brain, B Sensors, C Infrared, D Display and input, E Clock and power, F Passives, G Assembly and wiring, H Enclosure, T Tools. |
| `category` | Category name. |
| `part` | Name of the part. |
| `specification` | Model, value, or size. |
| `qty` | Number of pieces bought, ordered, or needed. Empty when the number is not recorded yet. |
| `unit_price_idr` | Price of one piece in Indonesian Rupiah, as a plain integer (no dots, no "Rp"). Empty when not known. |
| `line_total_idr` | `qty` x `unit_price_idr`. Empty when the unit price is not known. |
| `supplier` | Where the part was bought or ordered. Empty for parts we own and parts not bought yet. |
| `status` | See below. |
| `priority` | See below. |
| `notes` | Usage notes, warnings, and decisions. |

Allowed values of `status`:

| Value | Meaning |
|---|---|
| `bought` | Paid, being shipped. |
| `ordered` | Checked out, being packed. |
| `in-stock` | The team already owns it. |
| `missing` | Still needed, not bought yet. |

Allowed values of `priority`:

| Value | Meaning |
|---|---|
| `required` | The device cannot be built or tested without it. |
| `recommended` | Should be bought or used, but the device can work without it. |
| `optional` | Nice to have. |

## Status summary

Counted from `bom-v1.csv` (40 line items):

| Status | Line items |
|---|---|
| `bought` | 6 |
| `ordered` | 8 |
| `in-stock` | 14 |
| `missing` | 12 |

## Order totals

Paid on 18 December 2026:

| Supplier | Total (Rp) |
|---|---|
| CNC Store Bandung | 251,418 |
| Alfa Electronics | 149,109 |
| Eazyfast | 67,232 |
| Components subtotal | 467,759 |
| Kompakteknik (toolbox) | 67,069 |
| Total spent on 18 Dec | 534,828 |

The order totals are what was actually paid, including shipping and fees, so they do not equal the sum of the known unit prices in the CSV. Alfa Electronics has no per-item prices yet, and some Eazyfast prices are also missing. For CNC Store Bandung the known unit prices add up to Rp254,100, which is higher than the Rp251,418 paid; the reason (for example a discount or voucher) is not recorded.

## Key design decisions

All decided on 18 December 2026. They affect the parts list:

- Power comes through a 5.5 x 2.1 mm DC jack.
- No fan. The radar would see the fan blades as movement, and a fan is noisy in a bedroom.
- One portable device. It stands on a table or shelf, or hangs on a wall at 1 to 1.5 m, facing the bed, with the AC in view.
- Perfboard instead of a custom PCB, to save budget.
- OLED 0.96" display.
- Not in version 1: camera module, smart plug, STM32.

## Safety notes

- The device runs on 5V. Only the power adapter connects to 220V mains.
- The current adapter is **not SNI certified**. Run the QC test before use:
  - Output must be 4.8 to 5.25V, both with and without load.
  - After 1 hour it may be warm, but never hot.
  - Stop using it if it smells, hisses, or the case cracks.
  - During the first week, do not leave it on overnight unattended.
  - Replace it with an SNI-certified charger for the final version.
- Before the first power-on, use a multimeter in continuity mode between 5V and GND, and between 3V3 and GND. A beep means a short circuit: do not power the device.
- Never connect the adapter and the laptop USB at the same time. Unplug the adapter before uploading code.
- Never send a 5V signal into an ESP32 GPIO pin. The pins are 3.3V only.
- RTC DS3231 battery: the module has a battery charging circuit. With a non-rechargeable CR2032, remove the charging resistor/diode, or use an LIR2032. Raden must check this before the module is used.
- Raden (QC) must approve anything related to power before it is used.

## How to update this BOM

1. Create your own branch named `<first-name>/<short-task>`.
2. Edit `bom-v1.csv`. Change `status` when parts arrive, and add real prices when they are known. Keep the allowed values and the column order.
3. If you change a status, update the status summary above.
4. Open a pull request.

See also the [hardware folder overview](../README.md).
