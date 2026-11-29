-- Rollback:
--   UPDATE `quest_template_addon` SET `ExclusiveGroup`=0 WHERE `ID` IN (25200,25201);
--   UPDATE `quest_template_addon` SET `NextQuestID`=0 WHERE `ID`=25201;
-- Source: Cataclysm 4.3.4 world database (ref_cpp), quest_template_addon: 25201 The Ultimate Footbomb Uniform ExclusiveGroup -25200, NextQuestID 25204.
--   Legion 7.3.5 world database: 25200 Shredder Shutdown and 25201 both ExclusiveGroup -25200, NextQuestID 25204, PrevQuestID 25184 / 25200.
--   Release the Valves (25204) is offered only after Shredder Shutdown and The Ultimate Footbomb Uniform are both rewarded; ours offered it after
--   25200 alone and left 25201 without NextQuestID.
UPDATE `quest_template_addon` SET `ExclusiveGroup`=-25200 WHERE `ID` IN (25200,25201);
UPDATE `quest_template_addon` SET `NextQuestID`=25204 WHERE `ID`=25201;
