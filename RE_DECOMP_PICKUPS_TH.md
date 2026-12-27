# Platypus 2 — Real Decompilation Report (Phase 8: Enemy Bullets, Pickups & TYPE-4 Cooldown)

ถอดจากโมดูล x86 BlitzPlus แท้ใน `Platypus2.RWG` (`RCDATA /10/1111/1033`):

## 1. `_fp2enemy_bullet` (`0x02aa10..0x02afd0`, 1,472 ไบต์)
- **ฟังก์ชันที่เรียก**: `_fp2flash_create`
- **ค่าคงที่ Float ที่พบ**: `-10.0, 1.0, 610.0` (ลบกระสุนเมื่อออกนอกจอ X < `-10.0` หรือ Y > `610.0`)

## 2. `_fp2pickup_collect` (`0x079940..0x07a030`, 1,776 ไบต์)
- **ฟังก์ชันที่เรียก**: `_fp2debris_create`, `_fp2pickup_free`, `_fp2pickup_hit`, `_fp2player_addscore`, `_fp2sound_playfruit`, `_fp2sound_playpoints`, `_fp2view_transformy`

## 3. `_fp2pickup_create` (`0x077200..0x077aa0`, 2,208 ไบต์)
- **ค่าคงที่ Float ที่พบ**: `-250.0, -8.0, -7.0, -5.0, -4.0, -3.0, -2.0, 0.02, 0.25, 0.9, 2.0, 2.5, 3.0, 4.0, 100.0, 256.0, 400.0, 664.0`

## 4. การอัปเดตลง `src/main.cpp` (v5.0)
- **แก้คูลดาวน์จริงของ `TYPE-4` (`selected_ship_type == 3 && weapon_mode == 3`)**: จากเดิม `0.24f` (ช้ากว่า PC กว่า 2 เท่า) → **`7.0f / 60.0f` (`0.1167s`)** ตาม Assembly ที่ `0x0187f2..0x018846`
- **คงการแก้ไขและผลถอดโค้ดทั้งหมดจาก v4.7–v4.9.1**:
  - แก้บั๊กคอมไพล์ `fire_cooldown` (ผ่าน GitHub Actions `devkitPPC` แล้ว)
  - ปิด `SDL_RenderSetViewport` viewport shake บน GX2 ลดอาการกระพริบตอนยิง
  - ตรรกะ `_fp2player_setweapon` (`+599f`, ตัน `2969f`, รีเซ็ตคูลดาวน์เมื่อเปลี่ยนชนิดอาวุธ)
  - ตรรกะ `_fp2player_draw` (กระพริบขาวเฉพาะตอนไม่มีเกราะและ `(invuln % 4) >= 2`, เฟรมเกราะฟองสบู่ย้อนกลับ `7 - (t % 8)`)
  - ตารางคะแนนบอส/ศัตรูจริง (`boss3 = 5000`, `boss1/2/4/5 = 2000`, `bomber = 500`, `gunship = 250`, `saucer/mine = 100`)
  - เมนูและ UI ภาษาไทยครบ (`font_th.ttf`) + เลขอาร์เคดจาก `clay_font`
