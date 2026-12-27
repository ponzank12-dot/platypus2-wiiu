# Platypus 2 — Real Decompilation Report (Phase 5: Player Subsystem)

## 1. การค้นพบสำคัญใน `Platypus2.RWG`
- ส่วน `.text` ของ `Platypus2.RWG` (`VA 0x10001000`, `RawSz 0x86000`) มี **Entropy = 7.993** เนื่องจากถูกเข้ารหัสด้วยตัวห่อหุ้ม BlitzPlus runtime ของ Reflexive Arcade
- **แต่ส่วน `.rsrc` (`RCDATA /10/1111/1033`, File offset `0x0b7a24`, ขนาด `1,074,101` ไบต์) ไม่ได้เข้ารหัสเลย!** และเป็นโค้ด x86 BlitzPlus แท้ 100%:
  - `code`: **582,840 ไบต์** (`0x8e4b8`)
  - `syms`: **8,024 สัญลักษณ์** (ชื่อฟังก์ชัน `_fp2*`, เลเบลภายใน, และตัวแปร)
  - `rel_syms`: **16,901 จุดเชื่อม** (relative `CALL`/`JMP` ของฟังก์ชันและ runtime)
  - `abs_syms`: **6,970 จุดเชื่อม** (absolute references ของตัวแปร `_vp2*`, อาร์เรย์ `_ap2*`, คอนสแตนต์)

## 2. โครงสร้าง `struct Player` (ยืนยันจาก Assembly)
| Offset | ชื่อ/หน้าที่ | หลักฐาน |
|---|---|---|
| `+0x00` | `id` (int) | ใช้อ้างอิง `ap2player_img[id]` และ `player_die(id)` |
| `+0x10` | `active` (int/bool) | เช็กก่อนวาดใน `_fp2player_draw` |
| `+0x18` | `easy_hp` (int) | ลด 1 เมื่อ `_vp2game_easy != 0` ใน `_fp2player_damage` |
| `+0x1c` | `invuln` (int, frames) | ตั้งค่า `0x3c` (60 เฟรม) เมื่อโดนตีในโหมด easy; กระพริบด้วย `(invuln % 4) < 2` |
| `+0x30` | `x` (float) | ใช้คำนวณ `draw_x = x - dx * timer_deltaneg` |
| `+0x34` | `y` (float) | ใช้คำนวณ `draw_y = view_transformy(y - dy * timer_deltaneg, -1)` |
| `+0x38` | `dx` (float) | ความเร็วแกน X สำหรับ interpolate |
| `+0x3c` | `dy` (float) | ความเร็วแกน Y สำหรับ interpolate |
| `+0x44` | `frame` (int) | เฟรมยาน (0–4) |
| `+0x4c` | `reload_timer` (int) | รีเซ็ตเป็น 0 เมื่อเปลี่ยนชนิดอาวุธ |
| `+0x50` | `weapon` (int) | รหัสอาวุธปัจจุบัน |
| `+0x54` | `weapon_timer` (int) | เพิ่มทีละ `599` (`0x257`), ตันที่ `2969` (`0x45399000f`) |
| `+0x58` | `weapon_flash` (int) | ตั้งค่า `5` เฟรมเมื่อเปลี่ยนชนิดอาวุธ |
| `+0x60` | `pods` (int) | จำนวน Pod รอบยาน (ลด 1 เมื่อโดนตีใน `_fp2player_damage`) |
| `+0x64` | `shield_timer` (int) | เวลาคงเหลือของเกราะฟองสบู่; วาดเฟรม `7 - ((shield_timer >> 1) % 8)` |

## 3. โค้ด C++ ที่ถอดตรงจาก Assembly
### `_fp2player_setweapon(int player_id, int weapon_id)` (`0x017830..0x017960`)
```cpp
void player_setweapon(int player_id, int weapon_id) {
    Player* p = ap2player[player_id];
    if (weapon_id != p->weapon) {
        p->weapon_flash = 5;
        p->reload_timer = 0;
    }
    p->weapon = weapon_id;
    if (weapon_id == 0) {
        p->weapon_timer = 0;
    } else {
        p->weapon_timer = std::min(p->weapon_timer + 599, 2969);
    }
}
```

### `_fp2player_damage(int player_id, int amount)` (`0x016f20..0x017170`)
```cpp
void player_damage(int player_id, int amount) {
    if (game_cheat) return;
    if (game_continue || game_gameover || game_gamecompleted || game_leveldone) return;
    if (level_evaluation) return;
    if (amount <= 0) return;

    Player* p = ap2player[player_id];
    if (p->pods > 0) p->pods = std::max(0, p->pods - 1);

    if (game_easy) {
        if (p->invuln > 0) return;
        p->easy_hp -= 1;
        if (p->easy_hp >= 0) {
            p->invuln = 60;
            explosion_create(1, p->x, p->y, 0, 0);
            sound_playexplosion(2, 0);
            return;
        }
        p->easy_hp = 0;
    }
    player_die(p->id);
}
```

### `_fp2player_draw(int player_id)` (`0x01acc0..0x01b3f0`)
- ลำดับการวาด: Pod ด้านหลัง (`podz <= 0`) → ยานผู้เล่น → น้ำกระเซ็นเมื่อ `water_on > 1 && p->y > 562.0f` (วาดที่ `y = view_transformy(573.0f, -1)`, `x = draw_x - 2.0f`, เฟรม `level_time % 4`) → เกราะฟองสบู่ (`imgbubble`, `draw_y + 1.0f`, เฟรม `7 - ((shield_timer >> 1) % 8)`) → Pod ด้านหน้า (`podz > 0`)
- เงื่อนไขวาดยานปกติ vs ยานขาว (`imgwhite`):
  `if (p->invuln <= 0 || (p->invuln % 4) < 2 || p->shield_timer > 0)` วาดยานปกติ มิฉะนั้นวาด `imgwhite`
- Color Mask ที่แท้จริงจาก `_fp2player_init`:
  - `player1–3.bmp`: `(248, 248, 248)`, 5 เฟรม `60×49`, midhandle
  - `imgwhite`: `(255, 0, 255)`, 5 เฟรม `60×49`, midhandle
  - `bubble.png`: `(255, 0, 255)`, 8 เฟรม `64×64`, midhandle

## 4. เครื่องมือแกะโค้ดในโปรเจกต์
สคริปต์ `re/disasm_fp2.py` ใช้ `objdump -D -b binary -m i386 -M intel` พร้อมติดป้ายกำกับ `REL:` และ `ABS:` อัตโนมัติ ทำให้สามารถถอด `_fp2*` ฟังก์ชันใดก็ได้จากทั้ง 385 ฟังก์ชัน
