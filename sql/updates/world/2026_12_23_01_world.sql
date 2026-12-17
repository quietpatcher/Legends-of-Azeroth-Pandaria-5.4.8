-- The Blood Furnace: the chained Magtheridon (21174, guid 92038) no longer wanders around.
-- Source: warcraft.wiki.gg/wiki/Magtheridon (restrained and bound with magical chains; adventurers in Blood Furnace find him
--   chained); Cataclysm Preservation and SkyFire 5.4.8 world databases (MovementType 0).
-- Rollback: UPDATE creature SET MovementType=1, wander_distance=5 WHERE guid=92038.

UPDATE `creature` SET `MovementType`=0,`wander_distance`=0 WHERE `guid`=92038 AND `id`=21174;  -- Magtheridon, chained
