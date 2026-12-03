-- Wandering Isle (map 860, zone 5736): two blizzlike spawns that sit at spawnMask 0 and therefore never spawn.
-- Map 860 is open world (spawnMask 1 = normal); spawnMask 0 is "no difficulty", the row is never loaded.
-- Entities: creature 54567 Aysa Cloudsinger (guid 563545, 1135.16 3432.99 105.532, starts quest 29414) and
--   creature 57779 Huo (guid 561865, 1257.89 3925.59 127.856). Both are the only spawn of their kind that is hidden:
--   no duplicate within 25 yards, phaseMask 1, no PhaseId, no condition, no event row.
-- Cause: both rows come from the base database with spawnMask 0 and are untouched by our own updates.
-- Source: Wowhead MoP Classic npc 54567 (3 spawn points on the Wandering Isle; dev has 2 spawns with mask 1 and
--   this one, which is the third and sits ~4% away from the other two on the map) and npc 57779 (spawn point at 39.2 29.2,
--   which is the guid 561865 position); LegionCore 7.3.5 creature rows 243876 (id 54567, 1135.16 3432.99 105.53, mask 1,
--   phase 1) and 244099 (id 57779, mask 1, phase 1) have the same coordinates.
-- Rollback: UPDATE `creature` SET `spawnMask`=0 WHERE `guid` IN (563545,561865) AND `id` IN (54567,57779);
UPDATE `creature` SET `spawnMask`=1 WHERE `guid`=563545 AND `id`=54567 AND `spawnMask`=0;
UPDATE `creature` SET `spawnMask`=1 WHERE `guid`=561865 AND `id`=57779 AND `spawnMask`=0;
