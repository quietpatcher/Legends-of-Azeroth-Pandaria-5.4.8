-- Rollback:
--   INSERT IGNORE INTO `creature_queststarter` (`id`,`quest`) VALUES (38124,25184);
-- Source: Cataclysm 4.3.4 world database (ref_cpp) and Legion 7.3.5 world database, creature_queststarter: quest 25184 Wild Mine Cart Ride is started
--   only by the Mine Cart 39341. Our extra starter Assistant Greely 38124 offers 25184 in the mine, but the kill credit 39335 and the teleport come from
--   the SmartAI of the Mine Cart on accepting 25184 at the cart, so a quest taken from Greely never gets its credit.
DELETE FROM `creature_queststarter` WHERE `id`=38124 AND `quest`=25184;
