-- Lost Isles (zone 4720): gameobject spawns that only exist in phase 1 get the mask of their quest stage.
-- What a player sees today: Naga Banner 169006 and 9 firework objects at the Docks have phaseMask 1, so no goblin sees them.
-- Cause: default phase 1 on import; the island is phased per quest stage (client Phase id 179 = mask 1024, 185 = mask 65536).
-- Change: Naga Banner 202248 -> 1024 (reference row at 0.0 yd, Phase id 179); G_Firework01Red - Quest Phase 10 (203266) -> 65536 (all reference rows of the id carry Phase id 185, name says Quest Phase 10).
-- Source: Cataclysm Preservation sniff database (gameobject rows, map 648).
-- Rollback: UPDATE `gameobject` SET `phaseMask`=1 WHERE `zoneId`=4720 AND `guid` IN (169006,217168,217178,217194,217196,217204,217205,217215,217219,217238);
UPDATE `gameobject` SET `phaseMask`=1024 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (169006);
UPDATE `gameobject` SET `phaseMask`=65536 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (217168,217178,217194,217196,217204,217205,217215,217219,217238);
