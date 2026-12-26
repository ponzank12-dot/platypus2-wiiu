# Platypus 2 — Wii U Homebrew Port (v0.2)

โปรเจกต์พอร์ต **Platypus 2 (PC)** ลงเครื่อง **Nintendo Wii U** ด้วย `devkitPPC` + `wut` + `SDL2`
อ่านไฟล์ภาพ (`.bmp` / `.png`), เพลง (`.ogg`), เสียงเอฟเฟกต์ และสคริปต์ด่าน (`level1.dat`–`level5.dat`) **จากไฟล์เกม PC ของคุณบน SD Card โดยตรง**

---

## สิ่งที่เพิ่มเข้ามาใน v0.2
- **ตัวรันสคริปต์ด่านจริง (`level1.dat` – `level5.dat`):** อ่าน `delay_frames` + `opcode` (`1` = รอเวลา, `21` = เสกศัตรู, `22` = เสกเป็นกลุ่ม) พร้อมแปลง Little-Endian → Big-Endian อัตโนมัติสำหรับ PowerPC
- **HUD แบบในตัว (ไม่ต้องใช้ `SDL2_ttf`):** `src/font5x7.hpp` แสดง `LV`, `SCORE`, `RAPID`/`3-WAY`, `PRESS A OR + TO START`, และ `GAME OVER`
- **แอนิเมชันยานผู้เล่น:** สลับเฟรม `player1.bmp` – `player3.bmp`
- **ศัตรูยิงสวนได้:** ใช้ `data/enemies/bullet.bmp` และ `data/sound/enemybullet.ogg`
- **กล่อง Power-Up:** ดรอป `data/gfx/crate.bmp` สุ่มได้ปืน **Rapid** หรือ **3-Way Spread** พร้อมเสียง `powerup.ogg`, `rapid.ogg`, `3way.ogg`
- **สลับด่าน 1 → 5 อัตโนมัติ:** เปลี่ยนเพลง `music/level1.ogg` – `level5.ogg` และเร่งความเร็วฉาก
- **รองรับ Wii U Pro Controller (`KPAD`)** เพิ่มเติมจาก GamePad (`VPAD`)
- **GitHub Actions (`.github/workflows/build-wiiu.yml`):** คอมไพล์ `.wuhb` บนคลาวด์ได้ฟรีโดยไม่ต้องลง devkitPro ในเครื่อง

---

## วิธีที่ 1: คอมไพล์บนคลาวด์ผ่าน GitHub Actions (แนะนำ — ง่ายสุด)
1. สร้าง Repository ใหม่บน GitHub (Private หรือ Public ก็ได้)
2. แตกไฟล์ zip นี้แล้วอัปโหลดไฟล์ทั้งหมด (รวมโฟลเดอร์ `.github/workflows/build-wiiu.yml`) ขึ้นไป
3. เปิดแท็บ **Actions** → รอประมาณ 1–2 นาที → กดดาวน์โหลด **`Platypus2-WiiU`** จะได้ไฟล์ **`Platypus2.wuhb`** ทันที

## วิธีที่ 2: คอมไพล์เองบน PC (devkitPro MSYS2)
```bash
pacman -S wiiu-dev wiiu-sdl2 wiiu-sdl2_image wiiu-sdl2_mixer
make
```

---

## วิธีลงไฟล์บน SD Card เพื่อเทสบน Wii U / Cemu
```text
SD:/wiiu/apps/Platypus2/
├── Platypus2.wuhb
├── data/
│   ├── enemies/
│   ├── gfx/
│   ├── interface/
│   ├── layers/
│   ├── levels/
│   └── sound/
└── music/
```
จากนั้นเปิด `Platypus2.wuhb` ผ่าน **Aroma** บน Wii U จริง หรือเปิดบน **Cemu** (ตั้งค่า SD Card Path ให้ชี้ไปโฟลเดอร์ที่มี `wiiu/apps/Platypus2/`)

## ปุ่มควบคุม
- **ขยับยาน:** Analog Stick ซ้าย หรือ D-Pad
- **ยิง:** `A` / `B` / `Y` / `ZR`
- **เริ่มเกม / ลองใหม่:** `A` หรือ `+`
- **ออกจากเกม:** `-`
