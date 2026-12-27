# Platypus 2 PC — Reverse Engineering Phase 2 Report

แกะตารางศัตรูจาก **`Platypus2.RWG`** (ส่วน `.rsrc` ที่ `0x140d00`) พบรายชื่อศัตรู/วัตถุครบทั้ง **106 รายการ**:
- กลุ่มอาวุธ/สิ่งปลูกสร้าง: `bullet`, `flame`, `missile`, `laser`, `orb`, `glob`, `bomb`, `bombfrag`, `mine`, `rock`, `arch`, `pylon`, `telegraph`, `lava`, `buoy`, `dish`, `building`, `tank`, `wallgun`, `icbm`
- กลุ่มยานศัตรูหลัก: `domeship`, `domeship2`, `saucer`, `saucer2`, `saucerred`, `zipper`, `fish`, `fishred`, `homingfish`, `horseshoe`, `jumper`, `ray`, `v2ray`, `goldfish`, `hovergun`, `hoverlauncher`, `flipplane`, `flipplaneorange`, `bomber`, `lasersquid`, `gunsquid`, `lightningsquid`, `bombsquid`, `yellowie`, `greenie`, `reddie`, `gunship`, `lasership`, `flameship`, `homingship`, `car`, `gunboat`, `missileboat`, `flameboat`
- กลุ่มบอส: `boss1`, `boss2`, `boss2seg`, `boss2flyby`, `boss2segflyby`, `boss3`, `boss3base`, `boss4`, `boss5`, `boss5seg`, `boss5enter`, `boss6`, `boss6base`, `boss6arm`, `boss6eye`
- กลุ่มด่านท้าย: `worm`, `eyeball`, `blob`, `rollship`, `chicken`, `bug`, `tonsil`, `virus`, `spinner`, `fang`, `squid`, `podship`, `miniserpent`, `miniserpentseg`, `jumper`, `endlevel`

## การปรับใน v4.4
- เชื่อมตาราง `p[0]` จาก `level1–5.dat` เข้ากับสไปรต์จริงทั้ง 8 ชนิดแทนการสุ่ม `% 8`
- ดักค่า `enemy(22)` ระดับบอสของแต่ละด่าน (`60`, `58`, `63`, `62`, `82`) เพื่อเรียกบอสประจำด่านออกมาตรงจังหวะในสคริปต์จริง
