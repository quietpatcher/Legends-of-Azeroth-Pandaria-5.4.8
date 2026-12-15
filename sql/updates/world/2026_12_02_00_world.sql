-- To-do 521: Silverpine Forest, Hillsbrad Worgen (45254): guid 188172 is a duplicate of guid 188134.
-- Both spawns have the same entry, phase and spawnMask and sit 1.69 yd apart (740.7,1144.9,50.3 / 742.4,1145.2,50.0); no addon, event, pool, linked respawn, smart script or formation rows reference 188172.
-- Source: dev world DB duplicate scan (same entry, same phase, under 2 yd); no 5.4.8 source gives a spawn count for this spot, so the duplicate rule applies.
-- Rollback: re-insert the row (INSERT IGNORE ... guid 188172, id 45254, map 0, 742.386 1145.22 50.0086 o 0.186946, spawntime 60, wander 3, MovementType 1, curhealth 273, modelid 34346), see rollback_item521.sql.
DELETE FROM `creature` WHERE `guid`=188172 AND `id`=45254;
