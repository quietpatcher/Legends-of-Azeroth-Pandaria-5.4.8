-- Lost Isles (zone 4720): creature spawns that only exist in phase 1 become visible in the stage phase(s) of their reference spawn.
-- What a player sees today: these spawns (panthers, frogs, Kezan Citizens, Orc Battlesworn, Goblin Survivors, Frightened Miners) have phaseMask 1;
--   every goblin on the island is in phase 2 or higher from arrival (start 2, end 65536), so nobody ever sees them.
-- Cause: rows were imported with the default phase 1; the island is phased per quest stage (phase_definitions 4720, masks 2,4,8,1024,2048,4096,8192,16384,32768,65536 = client Phase ids 170,171,172,179,180,181,182,183,184,185).
-- Change: phaseMask 1 -> OR of the stage masks of all reference spawns of the same creature id within 10 yd (nearest rows 3-10 yd; rows within 3 yd were handled by an earlier update);
--   Frightened Miner (36344): all 21 reference rows on the map carry Phase id 171 (mask 4), id-level evidence. Exact duplicates (same id <3 yd, shared phase bit with an already visible spawn, or with another listed row) are left out on purpose.
-- Source: Cataclysm Preservation sniff database (creature rows, map 648, PhaseId 170-185). Distance rule checked on 50 already staged spawns of the same ids: 30 hits within 10 yd, 0 wrong (30 yd: 1 wrong).
-- Rollback: UPDATE `creature` SET `phaseMask`=1 WHERE `zoneId`=4720 AND `guid` IN (231383,232726,232759,232817,232835,232887,232902,232922,232925,232926,232927,232929,232933,232934,232938,232939,232943,232949,232955,232963,232964,232965,232971,232979,232980,232983,232990,232994,233005,233011,233014,233023,233026,233034,233036,233038,233039,233041,233049,233052,233063,233065,233067,233069,233071,233072,233077,233121,233177,233201,233202,233257,233261,233270,233272,233299,233999,234001,234005,234008,234010,234074,234524,234543,234563,234568,234576,234590,234595,234598,234601,234613,234627,234628,234645,234652,234659,234660,234666,234676,234681,234690,234785,234786,235262,235272,235282,235287,235293,235294,235301,235316,235317,235334,235346,235350,235356,235358,235364,235365,235369,235378,235380,371863,371864,372090,372091,372193,372194,372199,372202,372207,372209,372213,372215,372217,372247,372249,375869,375877,375879,375893,375902,375908);
UPDATE `creature` SET `phaseMask`=2 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (231383);
UPDATE `creature` SET `phaseMask`=4 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (371863,371864,372090,372091);
UPDATE `creature` SET `phaseMask`=1024 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232759,232817,232926,232927,232933,232934,232938,232980,232990,232994,233014,233041,233063,233065,233999,234543,234576,234598,234627,234652,234681,235293,235334,235358,235378);
UPDATE `creature` SET `phaseMask`=2048 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232963,233034,234676);
UPDATE `creature` SET `phaseMask`=3072 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232902,232949,232955,232964,233005,233026,233067,233072,234524,234666,234690,234785,235282,235301,235316,235356,235380);
UPDATE `creature` SET `phaseMask`=4096 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232887,232939,233023);
UPDATE `creature` SET `phaseMask`=5120 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232979,233011);
UPDATE `creature` SET `phaseMask`=6144 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (233257);
UPDATE `creature` SET `phaseMask`=7168 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (233069);
UPDATE `creature` SET `phaseMask`=8192 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (234008,234010,234613,234660);
UPDATE `creature` SET `phaseMask`=9216 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (233039,234001,234005,234074,234568,234595,234628);
UPDATE `creature` SET `phaseMask`=10240 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232726);
UPDATE `creature` SET `phaseMask`=11264 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232925,232943,232971,232983,233038,233049,234590,234786);
UPDATE `creature` SET `phaseMask`=13312 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (233036,233121);
UPDATE `creature` SET `phaseMask`=16384 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (233261,233270,233299,235262,235350,235364,235369);
UPDATE `creature` SET `phaseMask`=17408 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (235294);
UPDATE `creature` SET `phaseMask`=19456 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (235365);
UPDATE `creature` SET `phaseMask`=21504 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (233052,233071,233202);
UPDATE `creature` SET `phaseMask`=25600 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232922,233177);
UPDATE `creature` SET `phaseMask`=29696 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232965,233077);
UPDATE `creature` SET `phaseMask`=31744 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (232835,232929,233201,233272);
UPDATE `creature` SET `phaseMask`=32768 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (235272,372199,372207,372209,372213,372215,372217,372247);
UPDATE `creature` SET `phaseMask`=33792 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (234645,234659,235287);
UPDATE `creature` SET `phaseMask`=35840 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (234563);
UPDATE `creature` SET `phaseMask`=65536 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (372193,372194,372202,372249,375869,375877,375879,375893,375902,375908);
UPDATE `creature` SET `phaseMask`=101376 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (234601,235317,235346);
