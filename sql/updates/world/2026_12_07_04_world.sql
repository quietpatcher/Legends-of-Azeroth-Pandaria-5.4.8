-- DB/Quests: Lost Isles, quest 25267 "Message for Garrosh": the Battleworg spellclick (update 2026_12_07_03) also has to work while the quest is COMPLETE (it completes at accept; the delivery target is Garrosh), because "quest taken" only matches an INCOMPLETE quest.
-- Rollback:
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=18 AND `SourceGroup`=39610 AND `SourceEntry`=74031;
--   INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
--   (18,39610,74031,0,0,9,0,25267,0,0,0,0,0,'','Battleworg - Required quest active for spellclick (Message for Garrosh)'),
--   (18,39610,74031,0,0,8,0,25267,0,0,1,0,0,'','Battleworg - Forbidden rewarded quest for spellclick (Message for Garrosh)');
-- Source: player-path replay on dev: with the quest accepted (character_queststatus status 1 = complete) the click did nothing; with the same character forced to status 3 (incomplete) the click mounted the Battleworg vehicle. Core: CONDITION_QUESTTAKEN is true only for QUEST_STATUS_INCOMPLETE, CONDITION_QUEST_COMPLETE for complete and not rewarded.
-- Not proven: that the ridden vehicle can be driven (no movement seen in the replay).
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=18 AND `SourceGroup`=39610 AND `SourceEntry`=74031;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(18,39610,74031,0,0,9,0,25267,0,0,0,0,0,'','Battleworg - Quest incomplete (Message for Garrosh)'),
(18,39610,74031,0,1,28,0,25267,0,0,0,0,0,'','Battleworg - Quest complete, not rewarded (Message for Garrosh)');
