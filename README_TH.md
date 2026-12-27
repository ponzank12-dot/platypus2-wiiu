# Platypus 2 — Wii U Homebrew Port (v4.0 Thai PC-Accurate Edition)

พอร์ตเกม **Platypus 2 (PC)** ลงเครื่อง **Nintendo Wii U** ด้วย `devkitPPC` + `wut` + `SDL2`
- **ภาษาไทยเต็มระบบ** ด้วย **`font_th.ttf`** (`TA 8 bit.ttf` ที่แนบมาพร้อมในไฟล์ zip นี้แล้ว)
- **ตัวเลขคะแนนและเวลานับถอยหลัง** ใช้ฟอนต์ดินน้ำมันจริงของเกม PC (`data/font/font.png`)
- **สีฉากหลังทั้ง 5 ด่าน, เมฆ (`cloud1.bmp`), เรือ (`boat1.bmp`) และบอสหลายชิ้นส่วน** เทียบตรงจาก **วิดีโอ Walkthrough PC เต็ม 82 นาที** และไฟล์จริงใน `Platypus.2.7z`

## วิธีวางไฟล์บน SD Card
```text
SD:/wiiu/apps/Platypus2/
├── Platypus2.wuhb
├── font_th.ttf      ← มีให้ในชุดนี้แล้ว วางคู่กับ Platypus2.wuhb
├── data/            ← จาก Platypus.2.7z
└── music/           ← จาก Platypus.2.7z
```
