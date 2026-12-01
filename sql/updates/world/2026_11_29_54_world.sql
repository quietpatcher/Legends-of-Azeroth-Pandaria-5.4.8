-- Kalimdor master pet tamer dailies (Horde): 31871 Traitor Gluk, 31905 Grazzle the Great, 31906 Kela Grimtotem, 31907 Zoltan, 31908 Elena Flutterfly
-- Source: Wowhead MoP Classic quest=31871, 31905, 31908 (Daily, Side Horde, Start+End = the tamer); SkyFire 5.4.8 and
--   LegionCore 7.3.5 creature_queststarter/questender: each tamer starts and ends its own daily (all five).
--   Inert on its own: the five tamers have no spawn and npcflag 0 on world, and the pet battle against them needs core work.
-- Rollback: rollback_2026_11_29_54_world.sql
--   DELETE the starter and ender rows below (world had none for these quests).

DELETE FROM creature_queststarter WHERE quest IN (31871,31905,31906,31907,31908);
INSERT INTO creature_queststarter (id, quest) VALUES
(66352, 31871), -- Traitor Gluk
(66436, 31905), -- Grazzle the Great
(66452, 31906), -- Kela Grimtotem
(66442, 31907), -- Zoltan
(66412, 31908); -- Elena Flutterfly

DELETE FROM creature_questender WHERE quest IN (31871,31905,31906,31907,31908);
INSERT INTO creature_questender (id, quest) VALUES
(66352, 31871),
(66436, 31905),
(66452, 31906),
(66442, 31907),
(66412, 31908);
