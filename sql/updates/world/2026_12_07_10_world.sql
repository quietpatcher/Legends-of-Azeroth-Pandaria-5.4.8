-- DB/Gameobject: Upper Blackrock Spire (map 229) Dragonspire Hall puzzle starts as on retail: runes lit, doors closed.
-- Rollback:
--   UPDATE `gameobject` SET `state` = 1 WHERE `map` = 229 AND `id` IN (175194,175195,175196,175197,175198,175199,175200);
--   UPDATE `gameobject` SET `state` = 0 WHERE `map` = 229 AND `id` IN (175244,175705,175153);
-- Source: SkyFire and Cata Preservation world dumps (gameobject, map 229): Room 1-7 Runes 175194-175200 state 0 (GO_STATE_ACTIVE, lit),
--   doors 175244 / 175705 / 175153 state 1 (GO_STATE_READY, closed). Wowpedia "Dragonspire Hall" and the wow-pro UBRS guide: a room's rune
--   goes out when its orcs are dead, when all seven are out the doors to Pyroguard Emberseer open. Our rows had the values swapped (runes 1,
--   doors 0): doors open from the start, runes already out. Script instance_blackrock_spire counts a rune only while it is ACTIVE.
-- Emberseer runes 175266-175272 are not touched (event unchanged).
UPDATE `gameobject` SET `state` = 0 WHERE `map` = 229 AND `id` IN (175194,175195,175196,175197,175198,175199,175200);
UPDATE `gameobject` SET `state` = 1 WHERE `map` = 229 AND `id` IN (175244,175705,175153);
