# Platypus 2 — Native Wii U Port (v0.2)

เวอร์ชัน **v0.2** ผูกภาพและเสียงจริงจาก `Platypus.2.7z` เข้าไปครบแล้ว:
- **หน้า Title:** โหลด `logo1.png` + `sky.bmp` + `stars.bmp` + `title.ogg` (กด `A` / `START` / `SPACE` เพื่อเริ่มเกม)
- **Auto-Colorkey BMP:** ตรวจจับสีพื้นหลังอัตโนมัติ (รองรับทั้ง `(248,248,248)` ของสไปรต์ดินน้ำมัน และ `(0,0,0)` ของกระสุน/ระเบิด)
- **ภาพ/แอนิเมชันจริง:** ยานผู้เล่น (`player1..3.bmp`), กระสุน (`bulletfront.bmp`), ระเบิด 12 เฟรมแบบแสงบวก (`explosion_small1..12.bmp`, `explosion_big1..12.bmp`), ศัตรู 11 แบบจาก `data/enemies/*.bmp`, ฉากหลัง Parallax (`dune`/`hill`/`lava`/`snow`/`mountain`), ดาวเคราะห์ (`planet1..7.bmp`)
- **เสียงจริง:** `level1.ogg`–`level5.ogg`, `bullet.ogg`, `explosion1..4.ogg`
- **ปุ่มควบคุม Wii U:** D-Pad หรืออนาล็อกซ้ายบังคับยาน, `A`/`B` ยิง, `L`/`R` เปลี่ยนด่านทดสอบ 1–5

## วิธีเตรียมไฟล์เกม (Assets)
แตกโฟลเดอร์ `Platypus.2/data`, `Platypus.2/music`, `Platypus.2/localised` ไปวางไว้ที่:
- บน SD Card Wii U: `sd:/wiiu/apps/Platypus2/assets/`
- บน PC (ถ้าคอมไพล์เทสต์บน PC): `<โฟลเดอร์โปรเจกต์>/assets/`

## วิธีคอมไพล์เป็นไฟล์ `.wuhb` (เลือกวิธีใดวิธีหนึ่ง)
### วิธีที่ 1: ง่ายสุด (ไม่ต้องลง Linux/devkitPro ในเครื่อง)
1. อัปโหลดโฟลเดอร์นี้ขึ้น GitHub repository ส่วนตัว
2. ไปที่แท็บ **Actions** → รันเวิร์กโฟลว์ **Build Platypus 2 Wii U (.wuhb)** (ไฟล์ `.github/workflows/build-wiiu.yml` ทำให้แล้ว)
3. ดาวน์โหลดไฟล์ **`Platypus2_WiiU.wuhb`** ไปวางที่ `sd:/wiiu/apps/Platypus2/` แล้วเปิดเล่นบน Wii U (Aroma) ได้เลยครับ

### วิธีที่ 2: คอมไพล์บน WSL2 / Linux
```bash
dkp-pacman -S wiiu-dev wiiu-sdl2 wiiu-sdl2_image wiiu-sdl2_mixer
make -f Makefile.wiiu
```
