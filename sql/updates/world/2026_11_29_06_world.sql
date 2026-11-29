-- Krasarang Horde dailies 32221 Storming the Beach + 32214 Bilgewater Infiltrators: starter and ender Rivett Clutchpop (entry 67608, Domination Point, spawn 520929 area 6612 phase 4) get questgiver flag and queststarter/questender rows.
-- Source: SkyFire ref (creature_queststarter + creature_questender 67608 -> 32214, 32221; creature_template npcflag 2) and LegionCore 7.3.5 dump (same rows, npcflag 2); Wowhead mop-classic quest 32221/32214: Start and End = Rivett Clutchpop, Horde. Dev spawn position equals SkyFire/Legion (-1864.32, 2342.53).
-- Evidence level: HIGH (3 independent sources: SkyFire, Legion, Wowhead); ref_alex lacks the rows and has npcflag 0 (probable reason for the gap).
-- Rollback: rollback_rivett.sql

UPDATE creature_template SET npcflag = npcflag | 2 WHERE entry = 67608;
DELETE FROM creature_queststarter WHERE id = 67608 AND quest IN (32214, 32221);
DELETE FROM creature_questender WHERE id = 67608 AND quest IN (32214, 32221);
INSERT INTO creature_queststarter (id, quest) VALUES (67608, 32214), (67608, 32221);
INSERT INTO creature_questender (id, quest) VALUES (67608, 32214), (67608, 32221);
