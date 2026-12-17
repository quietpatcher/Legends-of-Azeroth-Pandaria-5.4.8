-- Jade Forest (zone 5785), Horde starting phase 5785/1 (Hellscream's Fist).
-- The definition had no condition, so every player, Alliance included, saw the gunship crew and objects
-- (phase mask bit 26) for good.
-- Now: Horde only, until The Final Blow! (31769) is rewarded. Turning it in casts Airship Crash 2 (131354).
-- Three Gunship Turrets (66674, 66676, 66677) also had bit 1 and would float in the normal phase.
--
-- Source: Wowhead MoP Classic quest 31769 (reward spell Airship Crash 2; player comment 5.4.2: other
-- players share the phase only after this quest); Wowpedia "Hellscream's Fist" (gunship is shot down).
--
-- Rollback:
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=25 AND `SourceGroup`=5785 AND `SourceEntry`=1;
--   UPDATE `creature` SET `phaseMask`=67108865 WHERE `id` IN (66674,66676,66677) AND `map`=870 AND `phaseMask`=67108864;

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=25 AND `SourceGroup`=5785 AND `SourceEntry`=1;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(25,5785,1,0,0,6,0,67,0,0,0,0,0,'','Jade Forest gunship phase: player is Horde'),
(25,5785,1,0,0,8,0,31769,0,0,1,0,0,'','Jade Forest gunship phase: The Final Blow! not rewarded');

UPDATE `creature` SET `phaseMask`=67108864 WHERE `id` IN (66674,66676,66677) AND `map`=870 AND `phaseMask`=67108865;
