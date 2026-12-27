# Platypus 2 — Real Decompilation Report (Phase 7: Enemies & Bosses 1–5)

ถอดโครงสร้าง ฟังก์ชันที่เรียก ค่าคงที่ Float และค่าจำนวนเต็ม (HP/คะแนน/ตัวนับเฟรม) จากโมดูล x86 BlitzPlus แท้ใน `Platypus2.RWG` (`RCDATA /10/1111/1033`):

| ฟังก์ชัน | Offset | ขนาด (B) | ฟังก์ชันสำคัญที่เรียก | ค่าคงที่ Integer เด่น |
|---|---|---|---|---|
| `_fp2enemy_mine` | `0x02db30..0x02ece0` | 4,528 | `debris_create`, `pickup_create`, `sound_playexplosion` | `20, 30, 100` |
| `_fp2enemy_saucer` | `0x033fa0..0x034710` | 1,904 | `player_angleto`, `sound_playenemybullet` | `100, 120, 125` |
| `_fp2enemy_saucer2` | `0x034710..0x034e80` | 1,904 | `player_angleto`, `sound_playenemybullet` | `100, 120, 125` |
| `_fp2enemy_saucerred` | `0x034e80..0x0353a0` | 1,312 | `debris_create`, `explosion_create` | `100, 120` |
| `_fp2enemy_bomber` | `0x03df90..0x03e7d0` | 2,112 | `pickup_create`, `smoke_create`, `sound_playclunk` | `20, 40, 100, 500` |
| `_fp2enemy_gunship` | `0x044060..0x044f50` | 3,824 | `parachute_create`, `player_angletonearest`, `sound_playenemybullet` | `20, 90, 120, 210, 250` |
| `_fp2enemy_boss1` | `0x04e2c0..0x04f670` | 5,040 | `enemy_endlevel`, `parachute_create`, `sound_playenemymissile`, `wave_create` | `20, 60, 120, 2000, 2400, 3600` |
| `_fp2enemy_boss2` | `0x04f670..0x050b40` | 5,328 | `enemy_endlevel`, `parachute_create`, `sound_playenemymissile`, `wave_create` | `20, 120, 1500, 2000, 3600` |
| `_fp2enemy_boss3` | `0x0530c0..0x055440` | 9,088 | `enemy_endlevel`, `scenery_create`, `sound_playenemylaser` | `450, 600, 1200, 5000` |
| `_fp2enemy_boss3base` | `0x055440..0x055ae0` | 1,696 | `debris_create`, `explosion_create` | `600` |
| `_fp2enemy_boss4` | `0x055ae0..0x056870` | 3,472 | `enemy_create`, `pickup_create`, `sound_playenemymissile` | `720, 900, 2000` |
| `_fp2enemy_boss5` | `0x056870..0x057e90` | 5,664 | `enemy_endlevel`, `layer_create`, `sound_playfire`, `wave_create` | `2000, 5100, 5400` |

## จุดสำคัญที่ยืนยันได้
- บอส 1–5 ทุกตัวใช้เสียงเฉพาะตามต้นฉบับจริง:
  - Boss 1, 2, 4: `sound_playenemymissile`
  - Boss 3: `sound_playenemylaser` (และมี `boss3base` แยก)
  - Boss 5: `sound_playfire`
- คะแนนจริงที่ดึงได้จากตารางจำนวนเต็มของฟังก์ชัน: `mine/saucer = 100`, `gunship = 250`, `bomber = 500`, `boss1/2/4/5 = 2000`, `boss3 = 5000`
