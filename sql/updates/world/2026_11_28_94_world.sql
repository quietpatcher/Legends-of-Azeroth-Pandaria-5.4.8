-- Rollback:
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=13 AND `SourceEntry`=73603;
-- Source: 5.4.8 SpellEffect.dbc: spell 73603 "Kaja'Cola Gives You IDEAS! (TM): Summon Assistant Greely" effect 0 = summon of entry 39199 with
--   implicit target 46 (destination at a nearby entry). The spell is force-cast by the reward spell 73604 of quest 25110, handed in at
--   Assistant Greely 38124 in the Gallywix Labor Mine; 38124 is the only creature the destination can refer to there.
-- Cause: without an implicit target condition the destination stays empty and the summon of 39199 does not happen, so the follow-up quests
--   25122, 25123 and 25125 have no quest giver.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=13 AND `SourceEntry`=73603;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(13,1,73603,0,0,31,0,3,38124,0,0,0,0,'','Summon Assistant Greely 39199 - destination at Assistant Greely 38124');
