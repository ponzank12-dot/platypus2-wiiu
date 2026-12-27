# Platypus 2 PC — Reverse Engineering Phase 1 Report

พบไฟล์ **`Platypus2.RWG`** (ขนาด 1,863,680 ไบต์) ซึ่งเป็น **PE32 Windows x86 executable ของตัวเกมจริง** (คอมไพล์ด้วย BlitzPlus + FMOD 3.75) **ไม่มีการเข้ารหัส** และยังมีชื่อฟังก์ชัน/ตัวแปรจริงครบถ้วน:
- ฟังก์ชันจริง **`_fp2*`**: **385 ฟังก์ชัน**
- ตัวแปรจริง **`_vp2*`**: **345 ตัวแปร**

## ตารางคำสั่ง `level1–5.dat` ของจริง (ดึงตรงจาก `Platypus2.RWG`)
| `type_id` | คำสั่งจริง | สถานะในพอร์ต v4.3 |
|---:|---|---|
| 0 | `none` | รองรับ |
| 1 | `wait` | รองรับ |
| 2 | `minplayers` | รอแกะ |
| 3 | `maxplayers` | รอแกะ |
| 4 | `endarea` | รอแกะ |
| 5 | `endlevel` | รอแกะ |
| 6 | `restart` | รอแกะ |
| 7 | `sky` | รอแกะ |
| 8 | `water` | รอแกะ |
| 9 | `lava` | รอแกะ |
| 10 | `wateryellow` | รอแกะ |
| 11 | `snow` | รอแกะ |
| 12 | `soot` | รอแกะ |
| 13 | `rain` | รอแกะ |
| 14 | `planet` | รอแกะ |
| 15–20 | `layerblock/unblock/range/cue/wait/reset` | รอแกะ |
| 21 | `wave` | รองรับพื้นฐาน |
| 22 | `enemy` | รองรับพื้นฐาน (แปลง Y จาก 480p->720p) |
| 23 | `scenery` | รอแกะ |
| 24 | `coins` | แก้เป็น Power-Up แล้ว |
| 25 | `x2` | รอแกะ |
| 26 | `pods` | แก้เป็น Power-Up แล้ว |
| 27 | `shield` | แก้เป็น เกราะฟองสบู่ แล้ว |
| 28 | `life` | แก้เป็น Power-Up แล้ว |
| 29 | `lightning` | แก้บั๊กจากบอสเป็น Power-Up แล้ว |
