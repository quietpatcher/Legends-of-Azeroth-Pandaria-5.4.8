-- Rollback of 2026_12_19_83_world.sql (values read from world on dev before the update).
REPLACE INTO `creature_queststarter` (`id`,`quest`) VALUES ('46654','27930');
DELETE FROM `gameobject_queststarter` WHERE `id`='206504' AND `quest`='27930';
