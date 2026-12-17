# hardware/

All physical designs of the AURA device.

> 🚧 There are no designs yet. The content will follow after the component specs are final.

## Planned content

| Folder | Content |
|---|---|
| `schematic/` | Circuit schematics |
| `pcb/` | PCB files and Gerber files for production |
| `bom/` | Bill of Materials: list of components, quantity, price, shop link |
| `enclosure/` | Enclosure design (STL/STEP for 3D printing) |
| `wiring/` | Wiring diagrams, photos of breadboard circuits |

## Rules

- Each PCB revision gets a version (`v0.1`, `v1.0`, ...), and its changes are written down.
- KiCad automatic backup files are already ignored.
- Raden (QC) must check anything that touches 220V mains.
- Maintainers: Faiz, Rajib. QC: Raden.

## License

The hardware designs in this folder use [CERN-OHL-P-2.0](LICENSE).
