-- DB/Quests: Silverpine Forest: Warlord Torok (44917) and Admiral Hatchet (44916) move from the Forsaken Rear Guard to the Sepulcher
-- after Lordaeron (27098) instead of standing in both places at once.
-- Rollback:
--   UPDATE `creature` SET `PhaseId`=0 WHERE (`guid`=186761 AND `id`=44917) OR (`guid`=186762 AND `id`=44916) OR (`guid`=4046100 AND `id`=44917) OR (`guid`=4046101 AND `id`=44916);
--   DELETE FROM `phase_area` WHERE `AreaId`=130 AND `PhaseId` IN (264,267);
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=130 AND `SourceGroup` IN (264,267);
--   UPDATE `quest_template_addon` SET `PrevQuestID`=0 WHERE `ID` IN (27226,27231);
-- Source: https://warcraft.wiki.gg/wiki/Warlord_Torok (initially at the Forsaken Rear Guard, relocates with Admiral Hatchet to the Sepulcher);
--   https://warcraft.wiki.gg/wiki/Sepulcher (after Lordaeron the area is phased, with Admiral Hatchet and Warlord Torok, formerly at the
--   Forsaken Rear Guard, stationed there); https://warcraft.wiki.gg/wiki/Hair_of_the_Dog_(quest) and
--   https://warcraft.wiki.gg/wiki/Reinforcements_from_Fenris (both: previous quest Lordaeron).
--   No source gives the retail phase ids: 264 (before) and 267 (after) are two Phase.dbc entries that nothing else in the database uses.
-- phase_area and creature.PhaseId are loaded at server start; quest_template_addon and conditions can be reloaded.
UPDATE `creature` SET `PhaseId`=264 WHERE (`guid`=186761 AND `id`=44917) OR (`guid`=186762 AND `id`=44916);
UPDATE `creature` SET `PhaseId`=267 WHERE (`guid`=4046100 AND `id`=44917) OR (`guid`=4046101 AND `id`=44916);

DELETE FROM `phase_area` WHERE `AreaId`=130 AND `PhaseId` IN (264,267);
INSERT INTO `phase_area` (`AreaId`,`PhaseId`,`Comment`) VALUES
(130,264,'Forsaken Rear Guard - Warlord Torok and Admiral Hatchet until Lordaeron is rewarded'),
(130,267,'The Sepulcher - Warlord Torok and Admiral Hatchet after Lordaeron');

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=130 AND `SourceGroup` IN (264,267);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(26,264,130,0,0,47,0,27098,64,0,1,0,0,'','Silverpine - phase 264 until Lordaeron is rewarded'),
(26,267,130,0,0,47,0,27098,64,0,0,0,0,'','Silverpine - phase 267 once Lordaeron is rewarded');

UPDATE `quest_template_addon` SET `PrevQuestID`=27098 WHERE `ID` IN (27226,27231);
