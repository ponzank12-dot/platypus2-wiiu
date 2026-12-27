# Platypus 2 — Wii U Homebrew Port (v2.0 Complete Thai Edition)

พอร์ตเกม **Platypus 2 (PC)** ลงเครื่อง **Nintendo Wii U** ด้วย `devkitPPC` + `wut` + `SDL2`
อ่านไฟล์ภาพ (`.bmp` / `.png`), เพลง (`.ogg`), เสียง (`.wav`/`.ogg`) และด่าน (`level1–5.dat`) จากไฟล์เกม PC ของคุณบน SD Card โดยตรง

## ฟีเจอร์ครบชุดใน v2.0
- **เมนูหลักแบบต้นฉบับ** (ท้องฟ้าค่ำ + หิมะโปรย, โลโก้ `PLATYPUS II` ลอยนุ่ม ๆ, `Citric Games`, `Idigicon`)
- **หน้าเลือกด่านแผนที่ดาวจริง (`levels1.png`)** พร้อมเพลง `music/levelselect.ogg` และยานบินไปจอดตามด่าน 1–5
- **หน้าเลือกแบบอาวุธยาน (`TYPE-1`–`TYPE-4`)** พร้อมเพลง `music/shipselect.ogg` และ **`laser.bmp`** สำหรับปืนหนัก TYPE-4
- **ศัตรูจริงครบ 8 ชนิด** (`saucer`, `bomber1`, `gunship` ยิงเล็งเป้า, `saucer_red`, `saucer2`, `mine`, `eyeball`, `blob`) + **บอลลูนลอยฟ้า**
- **บอสจริงครบทั้ง 5 ด่าน** (`boss1–5`) + เฟส 2 Rage Mode ยิงพัด 4 ทาง + แถบเตือนบอส + โบนัส **+1 ชีวิต** หลังปราบบอส
- **เกราะฟองสบู่ (`bubble.png`)** ดรอปจากกล่อง Power-Up กันกระสุนศัตรูได้ 1 ครั้ง
- **เศษระเบิดดินน้ำมันจริง (`debris1–4.png`)**, **จอสั่น**, **ไฟท้ายไอพ่น**, **Muzzle Flash**, **ระบบคอมโบ x1–x4**, **ตัวเลขคะแนนลอย**
- **หลอดความคืบหน้าระยะถึงบอส**, **เมนู Pause (กด `+`)** พร้อมหรี่เสียงเพลง, **หน้าชนะครบ 5 ด่าน**, **เซฟสถิติสูงสุด (`highscore.dat`)**
- **โหมดเล่น 2 คน Co-op** (`GamePad` = P1, `Pro Controller` = P2) พร้อมป้าย `P1`/`P2` และระบบรับดาเมจทั้งคู่
- **ภาษาไทย 8-bit เต็มระบบ + แคชฟอนต์ลื่น 60 FPS** (`font_th.ttf`) + **ไอคอนเกม & ภาพโหลด TV/GamePad บน Wii U Menu**

## วิธีวางไฟล์บน SD Card
```text
SD:/wiiu/apps/Platypus2/
├── Platypus2.wuhb
├── font_th.ttf      ← เปลี่ยนชื่อจาก TA 8 bit.ttf
├── data/            ← จาก Platypus.2.7z
└── music/           ← จาก Platypus.2.7z
```
