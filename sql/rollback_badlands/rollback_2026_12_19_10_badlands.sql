-- Rollback of 2026_12_19_10_world.sql (values read from world on dev before the update).
DELETE FROM `creature_queststarter` WHERE `id`='46654' AND `quest`='27829';
DELETE FROM `creature_queststarter` WHERE `id`='46654' AND `quest`='27894';
