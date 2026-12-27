# Platypus 2 — Real Decompilation Report (Phase 6: Update & Bullet Constants)

เอกสารนี้สรุปค่าคงที่และตรรกะที่ถอดจาก Assembly ของ `Platypus2.RWG` (`RCDATA /10/1111/1033`) ในฟังก์ชันหลัก 3 ตัว:

## 1. `_fp2player_update` (`0x017960..0x01acc0`, 13,152 ไบต์)
- **ฟังก์ชันที่เรียก**: `_fp2bullet_create`, `_fp2enemy_hitall`, `_fp2flash_create`, `_fp2pickup_collect`, `_fp2player_damage`, `_fp2player_respawn`, `_fp2player_setweapon`, `_fp2sound_play3way`, `_fp2sound_playbullet`, `_fp2sound_playpoints`, `_fp2sound_playpowerup`, `_fp2sound_playpulse`, `_fp2sound_playrapid`, `_fp2sound_playrocket`
- **ตัวแปร/อาร์เรย์หลัก**: `_ap2input_fire`, `_ap2input_movehorizontal`, `_ap2input_movevertical`, `_ap2player_reload_time`, `_ap2player_ship_type`, `_ap2player_ship_changed`, `_ap2player_podx/y/z/dx/dy/frame`
- **เงื่อนไขคูลดาวน์พิเศษ**: ถ้า `p->ship_type == 3` (`TYPE-4`) และ `p->weapon == 3` คูลดาวน์จะถูกบังคับเป็น **`7` เฟรม** (`0x7`)
- **ระยะเกิดกระสุนแกน X**: `p->x + 20.0f` (`0x41a00000`) จากจุดกึ่งกลางยาน
- **ค่าคงที่ Float ที่พบ**: `-2.0, 0.25, 0.5, 1.0, 2.0, 2.5, 3.0, 4.0, 5.0, 7.0, 8.0, 10.0, 14.0, 16.0, 20.0, 22.5, 28.0, 36.0, 40.0, 48.0, 50.0, 56.0, 562.0`

## 2. `_fp2bullet_create` (`0x01d5b0..0x01e460`, 3,760 ไบต์)
- **ค่าคงที่ Float ที่พบ**: `-24.0, -16.0, -5.0, 0.5, 1.0, 8.0, 12.0, 16.0, 20.0, 24.0, 40.0`

## 3. `_fp2bullet_update` (`0x01e4b0..0x021370`, 11,968 ไบต์)
- **ฟังก์ชันที่เรียก**: `_fp2bullet_create`, `_fp2bullet_free`, `_fp2debris_create`, `_fp2enemy_hitall`, `_fp2explosion_create`, `_fp2flash_create`, `_fp2pickup_shoot`, `_fp2smoke_create`, `_fp2sound_playexplosion`, `_fp2sound_playlightning`
- **ค่าคงที่ Float ที่พบ**: `0.2, 0.25, 0.85, 1.0, 2.0, 3.0, 5.0, 6.0, 9.0, 20.0, 48.0, 600.0`

## 4. การอัปเดตลง `src/main.cpp` (v4.8)
- นำตรรกะสะสมเวลาอาวุธจาก `_fp2player_setweapon` (`+599` เฟรม, สูงสุด `2969` เฟรม, และรีเซ็ต `fire_timer = 0` เมื่อเปลี่ยนชนิดปืน) ไปใส่จริง
- นำเงื่อนไขกระพริบขาวตอนอมตะจาก `_fp2player_draw` (`(!shield_active) && (invuln_f > 0) && ((invuln_f % 4) >= 2)`) ไปใส่จริง
- ปรับลำดับเฟรมเกราะฟองสบู่เป็นย้อนกลับ `7 - (t % 8)` ตาม `_fp2player_draw` (`0x01b1aa..0x01b1c6`)
- คงแพตช์แก้บั๊กกระพริบ GX2 Viewport จาก v4.7 ครบทั้งหมด
