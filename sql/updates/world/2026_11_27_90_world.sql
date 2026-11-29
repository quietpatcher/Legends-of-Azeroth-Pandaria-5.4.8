-- Sally "Salvager" Sandscrew (38511), Lost Isles camp: one spawn with phaseMask 6144 (2048+4096) is split into a 2048 spawn and a 4096 spawn.
-- Why: the 4096 stage holds the Oomlot Warrior wave (38531, 63 spawns within 30 yd of her); the single shared spawn is killed and
--   respawns every 6 minutes, so a player in the 2048 stage finds a corpse instead of the vendor.
-- Source: Cataclysm Preservation sniff creature rows: two spawns of id 38511 at the same spot (907.32, 2344.27), one with PhaseId 180 (mask 2048)
--   and one with PhaseId 181 (mask 4096). The 2048 stage has no Oomlot spawns in the sniff data (38531 only in PhaseId 181 and 182).
-- Rollback: DELETE FROM `creature` WHERE `guid`=5321001; UPDATE `creature` SET `phaseMask`=6144 WHERE `guid`=232710; (also in rollback_sync144db.sql)
UPDATE `creature` SET `phaseMask`=2048 WHERE `guid`=232710 AND `id`=38511 AND `phaseMask`=6144;
INSERT INTO `creature` (`guid`,`id`,`map`,`zoneId`,`areaId`,`spawnMask`,`phaseMask`,`phaseId`,`phaseGroup`,`modelid`,`equipment_id`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`spawntimesecs_max`,`wander_distance`,`currentwaypoint`,`curhealth`,`curmana`,`MovementType`,`npcflag`,`npcflag2`,`unit_flags`,`unit_flags2`,`dynamicflags`,`ScriptName`,`walk_mode`,`VerifiedBuild`)
SELECT 5321001,`id`,`map`,`zoneId`,`areaId`,`spawnMask`,4096,`phaseId`,`phaseGroup`,`modelid`,`equipment_id`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`spawntimesecs_max`,`wander_distance`,`currentwaypoint`,`curhealth`,`curmana`,`MovementType`,`npcflag`,`npcflag2`,`unit_flags`,`unit_flags2`,`dynamicflags`,`ScriptName`,`walk_mode`,`VerifiedBuild`
FROM `creature` WHERE `guid`=232710 AND `id`=38511 AND `phaseMask`=2048
AND NOT EXISTS (SELECT 1 FROM (SELECT `guid` FROM `creature` WHERE `guid`=5321001) x);
