-- DB/Creatures: Ruins of Gilneas: Arthura (45314) at Forsaken Forward Command hovers above the ground instead of standing half sunk in it.
-- Rollback:
--   DELETE FROM `creature_movement_override` WHERE `SpawnId`=306596;
-- Source: retail footage of To Forsaken Forward Command (https://www.youtube.com/watch?v=IUgnExIz5Ak, the val'kyr at Forward Command is in
--   the air above the ground and beats her wings). Own client replay on the test realm: the spawn stands 3 yards above the terrain in the
--   database, but without a flight flag she is a ground creature and the client shows her on the ground with the lower half of her body
--   inside the terrain. Flight=1 (gravity off, as on the Arthura 44610 at the Sepulcher) keeps her at her spawn height.
-- creature_movement_override can be reloaded; the creature picks the flags up when it is created again (server start).
DELETE FROM `creature_movement_override` WHERE `SpawnId`=306596 AND EXISTS (SELECT 1 FROM `creature` WHERE `guid`=306596 AND `id`=45314);
INSERT INTO `creature_movement_override` (`SpawnId`,`Ground`,`Swim`,`Flight`,`Rooted`)
SELECT `guid`,0,0,1,0 FROM `creature` WHERE `guid`=306596 AND `id`=45314;
