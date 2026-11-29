-- Pandaria (map 870): 4 creature and 6 gameobject spawns with phaseMask 4 go to phaseMask 1.
-- What a player sees today: 3x Horde Yak 59679, Shieldwall Engineer 67971, 4x Undisturbed Soil 216419, Ghost Iron Deposit 209311 and
-- Rich Ghost Iron Deposit 209328 are invisible to everybody, because nothing gives a player phase mask 4 at those places.
-- Source: the LegionCore 7.3.5 world database and SkyFire both list the same entry at the same position (within 3 yd) in the standard phase
-- (Horde Yak: both; Shieldwall Engineer: SkyFire, 0.6 yd; Undisturbed Soil: LegionCore, 0.0 yd; Ghost Iron Deposit: LegionCore, 2.8 yd;
-- Rich Ghost Iron Deposit: SkyFire, 1.6 yd). Wowhead (mop-classic) lists these entries in the open world.
-- Rollback: UPDATE `creature` SET `phaseMask`=4 WHERE `map`=870 AND `phaseMask`=1 AND `guid` IN (508481,508493,508499,517320); UPDATE `gameobject` SET `phaseMask`=4 WHERE `map`=870 AND `phaseMask`=1 AND `guid` IN (546083,546084,546086,546095,520330,521013);
UPDATE `creature` SET `phaseMask`=1 WHERE `map`=870 AND `phaseMask`=4 AND `guid` IN (508481,508493,508499,517320);
UPDATE `gameobject` SET `phaseMask`=1 WHERE `map`=870 AND `phaseMask`=4 AND `guid` IN (546083,546084,546086,546095,520330,521013);
