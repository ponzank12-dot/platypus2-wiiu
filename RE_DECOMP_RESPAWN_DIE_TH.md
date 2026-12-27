# Platypus 2 — Real Decompilation Report (Phase 9: Respawn & Death)

ถอดจากโมดูล x86 BlitzPlus แท้ใน `Platypus2.RWG` (`RCDATA /10/1111/1033`):

## 1. `_fp2player_respawn` (`0x016bb0..0x016f20`, 880 ไบต์)
- **จำนวนชีวิตตอน Continue**: **`5`** (`0x5` ที่ `0x016c9c`)
- **HP ในโหมด Easy ต่อ 1 ชีวิต**: **`3`** (`0x3` ที่ `0x016d4c`)
- **อมตะหลังเกิดใหม่ (`invuln`)**: **`90` เฟรม** (`0x5a` = **`1.5` วินาที** ที่ `0x016dce`)
- **รีเซ็ตอาวุธหลังตาย**: `weapon = 0`, `weapon_timer = 0`, และในโหมด Continue รีเซ็ต `pods = 0`, `score = 0`

## 2. `_fp2player_die` (`0x017170..0x0174e0`, 880 ไบต์)
- เรียก `explosion_create(1, p->x, p->y, 0, 0)`
- สร้างเศษดินเหนียวที่ **`(p->x, p->y - 5.0f)`**:
  - ผู้เล่น 1 (`id == 0`): `debris_create(8, x, y-5, 4, 1)` และ `debris_create(5, x, y-5, 4, 1)`
  - ผู้เล่น 2 (`id == 1`): `debris_create(2, x, y-5, 8, 1)`

## 3. การอัปเดตลง `src/main.cpp` (v5.3)
- เมื่อ P1 หรือ P2 ตาย (ไม่มีเกราะ) → ตั้งอมตะเกิดใหม่ **`1.5f`** (`90` เฟรม ตาม PC) แทน `2.0f` และรีเซ็ตอาวุธกลับเป็นอาวุธเริ่มต้นของยานที่เลือก (`weapon_mode = selected_ship_type; weapon_timer = 0.0f;`)
