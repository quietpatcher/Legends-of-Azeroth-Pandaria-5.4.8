-- Rollback of 2026_12_19_03_world.sql (values read from world on dev before the update).
REPLACE INTO `creature_queststarter` (`id`,`quest`) VALUES ('46654','27764');
DELETE FROM `quest_template_addon` WHERE `ID`='27765';
DELETE FROM `quest_template_addon` WHERE `ID`='27766';
REPLACE INTO `quest_template_addon` (`ID`,`MaxLevel`,`AllowableClasses`,`SourceSpellID`,`PrevQuestID`,`NextQuestID`,`ExclusiveGroup`,`RewardMailTemplateID`,`RewardMailDelay`,`RequiredSkillID`,`RequiredSkillPoints`,`RequiredMinRepFaction`,`RequiredMaxRepFaction`,`RequiredMinRepValue`,`RequiredMaxRepValue`,`ProvidedItemCount`,`SpecialFlags`,`ScriptName`) VALUES ('27765','0','0','0','0','27770','0','0','0','0','0','0','0','0','0','0','0','');
REPLACE INTO `quest_template_addon` (`ID`,`MaxLevel`,`AllowableClasses`,`SourceSpellID`,`PrevQuestID`,`NextQuestID`,`ExclusiveGroup`,`RewardMailTemplateID`,`RewardMailDelay`,`RequiredSkillID`,`RequiredSkillPoints`,`RequiredMinRepFaction`,`RequiredMaxRepFaction`,`RequiredMinRepValue`,`RequiredMaxRepValue`,`ProvidedItemCount`,`SpecialFlags`,`ScriptName`) VALUES ('27766','0','0','0','0','27770','0','0','0','0','0','0','0','0','0','0','0','');
