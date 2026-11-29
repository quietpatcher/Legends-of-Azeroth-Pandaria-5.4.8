-- Lost Isles (zone 4720): gameobject spawns that exist only in phase 1 get the phase mask of their quest stage.
-- Change: phaseMask of the 56 listed guids set to the mask of the single client phase id of the reference spawn (id 170=2, 180=2048, 182=8192, 183=16384, 184=32768).
-- Source: Cataclysm Preservation sniff database spawn with the same id within 3 yd and exactly one phase id; mapping client phase id -> our mask cross-checked against the spawns of the same zone that already carry a stage mask (the mapped mask is contained in the existing mask in at least 80% of at least 10 matches); sniff-less, multi-phase, duplicate and unproven-mapping spawns are left untouched.
-- Rollback: UPDATE `gameobject` SET `phaseMask`=1 WHERE `zoneId`=4720 AND `guid` IN (the guids of the UPDATE statements below); (the update only touches rows that still have phaseMask 1, so the same guid lists restore the original state).

UPDATE `gameobject` SET `phaseMask`=2 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (168809);
UPDATE `gameobject` SET `phaseMask`=2048 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (169095);
UPDATE `gameobject` SET `phaseMask`=8192 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (169125);
UPDATE `gameobject` SET `phaseMask`=16384 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (217155,217156);
UPDATE `gameobject` SET `phaseMask`=32768 WHERE `phaseMask`=1 AND `zoneId`=4720 AND `guid` IN (216938,216939,216962,216979,216980,216981,216982,216983,216984,216985,216986,216987,216994,216995,216996,216997,216998,216999,217000,217001,217002,217003,217008,217009,217010,217011,217012,217013,217016,217017,217018,217019,217020,217021,217022,217023,217026,217027,217028,217029,217030,217031,217032,217033,217034,217035,217036,217037,217038,217040,217041);
