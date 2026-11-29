-- Rollback:
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=13 AND `SourceEntry`=73631;
--   INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
--   (13,1,73631,0,0,31,0,3,39199,0,0,0,0,'',NULL);
-- Source: 5.4.8 SpellEffect.dbc: spell 73607 (aura on the player, started by reward spell 73604 of quest 25110) triggers spell 73631 every second;
--   spell 73631 "Kaja'Cola Gives You IDEAS! (TM): Dummy To Assistant Greely" = dummy effect, source caster, area entry within 12 yd.
--   The dummy calls the personal Assistant Greely 39199 back when the player has none (spell script spell_kcgyi_assistant_greely), so it must hit
--   the stationary Assistant Greely 38124 of the Gallywix Labor Mine, the only Greely that exists while the summon is gone. With the summon 39199
--   itself as the target it can never hit when she is missing, and she never comes back after a logout or a death.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=13 AND `SourceEntry`=73631;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(13,1,73631,0,0,31,0,3,38124,0,0,0,0,'','Dummy To Assistant Greely 73631 - hits Assistant Greely 38124');
