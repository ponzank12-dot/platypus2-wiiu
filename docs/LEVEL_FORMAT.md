# Platypus 2 Data & Level Format Analysis

## 1. Archive Summary (`Platypus.2.7z`)
- Executable: `Platypus.2/Platypus2.exe` (Native Windows C/C++, ReflexiveArcade)
- Total files: 1,187 (all game assets are loose and unencrypted)
  - `data/enemies`: 146 files
  - `data/gfx`: 146 files
  - `data/layers`: 583 files
  - `data/scenery`: 163 files
  - `data/interface`: 21 files
  - `data/planets`: 7 files
  - `data/font`: 5 files
  - `data/sound`: 32 files (`.wav`)
  - `music`: 9 files (`.ogg`)
  - `data/levels`: 6 files (`level0.dat` – `level5.dat`)
  - `localised`: `English.txt`, `French.txt`, `German.txt`, `Italian.txt`, `Spanish.txt`

## 2. Level File Binary Format (`level0.dat` – `level5.dat`)
Fixed-size **40-byte records** (10 × little-endian `int32`):
`[delay, opcode, p0, p1, p2, p3, p4, p5, p6, p7]`

| File | Bytes | Records | Max Delay |
|---|---:|---:|---:|
| `level0.dat` | 1,400 | 35 | 400 |
| `level1.dat` | 24,720 | 618 | 450 |
| `level2.dat` | 27,400 | 685 | 470 |
| `level3.dat` | 28,280 | 707 | 300 |
| `level4.dat` | 32,560 | 814 | 600 |
| `level5.dat` | 25,640 | 641 | 300 |

## 3. All 25 Unique Opcodes Found
- `op=1` (486×): Wait / timing marker
- `op=2` (92×), `op=4` (20×): Loop / section markers
- `op=6` (1×, L0): Title/attract action
- `op=7` (8×): Camera/scroll boundary (e.g. `360, -2`)
- `op=8, 9, 10`: Level theme / weather / planet config
- `op=11, 12, 13`: Effect intensity
- `op=14, 15, 16, 17, 18`: Parallax layer & scenery setup
- `op=21` (1,051×): Spawn enemy by ID (`p0 = enemy_id`)
- `op=22` (352×): Spawn enemy by ID at Y (`p0 = enemy_id, p1 = y`)
- `op=23` (665×): Spawn scenery / prop
- `op=24–29`: Wave / boss / end-of-level triggers
