-- This file is part of the guild recruiters, a module for the Legends of Azeroth Pandaria Project.
--
-- This program is free software; you can redistribute it and/or modify it
-- under the terms of the GNU General Public License as published by the
-- Free Software Foundation; either version 2 of the License, or (at your
-- option) any later version.
--
-- This program is distributed in the hope that it will be useful, but WITHOUT
-- ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
-- FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
-- more details.
--
-- You should have received a copy of the GNU General Public License along
-- with this program. If not, see <http://www.gnu.org/licenses/>.

-- World database.
-- Guild recruiters (990014 Alliance, 990015 Horde) where the starting zones end, with the texts of their talk and the
-- short quests 99104/99105 that they give and take. Not in the original game. Can be run again.
-- Optional, and only useful with GuildRecruiter.Enable = 1. The guilds on offer are in the characters database:
-- guild_recruiter_characters.sql.
-- Check first that nothing else on your server uses these ids, the file replaces them: creature_template 990014 and 990015,
-- quest_template 99104 and 99105, npc_text 9900101 to 9900117, broadcast_text 2000990101 to 2000990117. The spawns, models,
-- texts, translations, conditions, objectives and quest links that belong to these creatures and quests are replaced as well.

DELETE FROM `creature_template` WHERE entry IN (990014,990015);
INSERT INTO `creature_template` (`entry`, `difficulty_entry_1`, `difficulty_entry_2`, `difficulty_entry_3`, `difficulty_entry_4`, `difficulty_entry_5`, `KillCredit1`, `KillCredit2`, `name`, `femaleName`, `subname`, `IconName`, `gossip_menu_id`, `minlevel`, `maxlevel`, `exp`, `exp_unk`, `faction`, `npcflag`, `npcflag2`, `speed_walk`, `speed_run`, `scale`, `rank`, `dmgschool`, `BaseAttackTime`, `RangeAttackTime`, `unit_class`, `unit_flags`, `unit_flags2`, `dynamicflags`, `family`, `trainer_type`, `trainer_class`, `trainer_race`, `type`, `type_flags`, `type_flags2`, `lootid`, `pickpocketloot`, `skinloot`, `resistance1`, `resistance2`, `resistance3`, `resistance4`, `resistance5`, `resistance6`, `spell1`, `spell2`, `spell3`, `spell4`, `spell5`, `spell6`, `spell7`, `spell8`, `PetSpellDataId`, `VehicleId`, `mingold`, `maxgold`, `AIName`, `MovementType`, `HoverHeight`, `Health_mod`, `Mana_mod`, `Mana_mod_extra`, `Armor_mod`, `RacialLeader`, `questItem1`, `questItem2`, `questItem3`, `questItem4`, `questItem5`, `questItem6`, `movementId`, `RegenHealth`, `VignetteID`, `TrackingQuestID`, `mechanic_immune_mask`, `flags_extra`, `ScriptName`, `VerifiedBuild`) VALUES
('990014','0','0','0','0','0','0','0','Guild Recruiter Aldwin','0','Guild Recruitment','','0','50','50','0','0','12','3','0','1','1.14286','1','0','0','2000','2000','1','512','2048','0','0','0','0','0','7','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','','0','1','1.25','1','1','1','0','0','0','0','0','0','0','0','1','0','0','0','2','npc_guild_recruiter','15595'),
('990015','0','0','0','0','0','0','0','Guild Recruiter Urtrun','0','Guild Recruitment','','0','45','45','0','0','29','3','0','1','1.14286','1','0','0','2000','2000','1','512','2048','0','0','0','0','0','7','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','','0','1','1.2','1','1','1','0','0','0','0','0','0','0','0','1','0','0','0','2','npc_guild_recruiter','15595');

DELETE FROM `creature_template_model` WHERE CreatureID IN (990014,990015);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`) VALUES
('990014','0','2974','1','1','15595'),
('990015','0','1392','1','1','15595');

DELETE FROM `quest_template` WHERE ID IN (99104,99105);
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestPackageID`, `QuestSortID`, `QuestInfoID`, `SuggestedGroupNum`, `RewardNextQuest`, `RewardXPDifficulty`, `RewardMoney`, `RewardBonusMoney`, `RewardDisplaySpell`, `RewardSpell`, `RewardHonor`, `RewardKillHonor`, `StartItem`, `Flags`, `FlagsEx`, `RewardItem1`, `RewardAmount1`, `RewardItem2`, `RewardAmount2`, `RewardItem3`, `RewardAmount3`, `RewardItem4`, `RewardAmount4`, `ItemDrop1`, `ItemDropQuantity1`, `ItemDrop2`, `ItemDropQuantity2`, `ItemDrop3`, `ItemDropQuantity3`, `ItemDrop4`, `ItemDropQuantity4`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`, `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`, `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `RewardChoiceItemID5`, `RewardChoiceItemQuantity5`, `RewardChoiceItemID6`, `RewardChoiceItemQuantity6`, `POIContinent`, `POIx`, `POIy`, `POIPriority`, `RewardTitle`, `RewardArenaPoints`, `RewardSkillLineID`, `RewardNumSkillUps`, `PortraitGiver`, `PortraitTurnIn`, `RewardFactionID1`, `RewardFactionValue1`, `RewardFactionOverride1`, `RewardFactionID2`, `RewardFactionValue2`, `RewardFactionOverride2`, `RewardFactionID3`, `RewardFactionValue3`, `RewardFactionOverride3`, `RewardFactionID4`, `RewardFactionValue4`, `RewardFactionOverride4`, `RewardFactionID5`, `RewardFactionValue5`, `RewardFactionOverride5`, `RewardFactionFlags`, `RewardCurrencyID1`, `RewardCurrencyQty1`, `RewardCurrencyID2`, `RewardCurrencyQty2`, `RewardCurrencyID3`, `RewardCurrencyQty3`, `RewardCurrencyID4`, `RewardCurrencyQty4`, `AcceptedSoundKitID`, `CompleteSoundKitID`, `AreaGroupID`, `TimeAllowed`, `AllowableRaces`, `LogTitle`, `LogDescription`, `QuestDescription`, `AreaDescription`, `PortraitGiverText`, `PortraitGiverName`, `PortraitTurnInText`, `PortraitTurnInName`, `QuestCompletionLog`, `VerifiedBuild`) VALUES
('99104','2','1','1','0','0','0','0','0','5','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','890','878','0','0','18875469','Finding a Guild','Ask the guild recruiter which guilds are looking for members.','You have found your feet here, $N, and the road ahead is a long one to walk alone. Several guilds have asked me to look out for new members.$B$BAsk me about them whenever you like. I will put a question or two to you and name the ones that suit you. Nobody signs you up without your say-so, and you can always come back later.','','','','','','Speak to the guild recruiter.','0'),
('99105','2','1','1','0','0','0','0','0','5','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','890','878','0','0','33555378','Finding a Guild','Ask the guild recruiter which guilds are looking for members.','You have found your feet here, $N, and the road ahead is a long one to walk alone. Several guilds have asked me to look out for new members.$B$BAsk me about them whenever you like. I will put a question or two to you and name the ones that suit you. Nobody signs you up without your say-so, and you can always come back later.','','','','','','Speak to the guild recruiter.','0');

DELETE FROM `quest_template_addon` WHERE ID IN (99104,99105);
INSERT INTO `quest_template_addon` (`ID`, `MaxLevel`, `AllowableClasses`, `SourceSpellID`, `PrevQuestID`, `NextQuestID`, `ExclusiveGroup`, `RewardMailTemplateID`, `RewardMailDelay`, `RequiredSkillID`, `RequiredSkillPoints`, `RequiredMinRepFaction`, `RequiredMaxRepFaction`, `RequiredMinRepValue`, `RequiredMaxRepValue`, `ProvidedItemCount`, `SpecialFlags`, `ScriptName`) VALUES
('99104','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0',''),
('99105','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','');

DELETE FROM `quest_offer_reward` WHERE ID IN (99104,99105);
INSERT INTO `quest_offer_reward` (`ID`, `RewardText`) VALUES
(99104, 'Good. Ask me about the guilds when you are ready. There is no hurry.'),
(99105, 'Good. Ask me about the guilds when you are ready. There is no hurry.');

-- Not for bots and not for players who already have a guild (the script); the level condition is always true and is
-- only there because a condition needs a type.
DELETE FROM `conditions` WHERE SourceTypeOrReferenceId=19 AND SourceEntry IN (99104,99105);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(19,0,99104,0,0,27,0,1,3,0,0,0,0,'cond_guild_recruiter','Finding a Guild (Alliance): real players without a guild'),
(19,0,99105,0,0,27,0,1,3,0,0,0,0,'cond_guild_recruiter','Finding a Guild (Horde): real players without a guild');

DELETE FROM `quest_template_locale` WHERE ID IN (99104,99105);

DELETE FROM `creature_template_locale` WHERE entry IN (990014,990015);

DELETE FROM `creature_template_addon` WHERE entry IN (990014,990015);

DELETE FROM `quest_objective` WHERE questId IN (99104,99105);

DELETE FROM `creature_queststarter` WHERE id IN (990014,990015);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
('990014','99104'),
('990015','99105');

DELETE FROM `creature_questender` WHERE id IN (990014,990015);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
('990014','99104'),
('990015','99105');

-- What the recruiters say: npc_text 9900100 + guildrecruiter::Text. The client asks for the text by its broadcast id
-- and keeps both in its cache, so give a changed text new ids or clear the cache of the client.
DELETE FROM `broadcast_text` WHERE ID BETWEEN 2000990101 AND 2000990117;
INSERT INTO `broadcast_text` (`ID`, `LanguageID`, `Text`, `Text1`, `VerifiedBuild`) VALUES
(2000990101,0,'Welcome, $N. I keep the rolls for a few guilds that are looking for new members.$B$BAnswer a question or two and I will tell you which of them suit you. You decide whether you join, and you can come back whenever you like.','Welcome, $N. I keep the rolls for a few guilds that are looking for new members.$B$BAnswer a question or two and I will tell you which of them suit you. You decide whether you join, and you can come back whenever you like.',0),
(2000990102,0,'What would you like to do in a guild?','What would you like to do in a guild?',0),
(2000990103,0,'The members of a guild can be bots or other players. Would you like to meet other players there?','The members of a guild can be bots or other players. Would you like to meet other players there?',0),
(2000990104,0,'And how often do you play?','And how often do you play?',0),
(2000990105,0,'These guilds suit you. Which one would you like to join?','These guilds suit you. Which one would you like to join?',0),
(2000990106,0,'I will be honest with you: none of the guilds that suit you has any other players yet. You would be the first.$B$BThese are the ones I can offer.','I will be honest with you: none of the guilds that suit you has any other players yet. You would be the first.$B$BThese are the ones I can offer.',0),
(2000990107,0,'A fine choice. Shall I put your name on the roll?','A fine choice. Shall I put your name on the roll?',0),
(2000990108,0,'Done. Your name is on the roll. Say hello in guild chat, and good luck out there, $N.','Done. Your name is on the roll. Say hello in guild chat, and good luck out there, $N.',0),
(2000990109,0,'You already have a guild, $N. If you ever leave it, come and see me.','You already have a guild, $N. If you ever leave it, come and see me.',0),
(2000990110,0,'None of the guilds is taking new members at the moment. Please come back another time.','None of the guilds is taking new members at the moment. Please come back another time.',0),
(2000990111,0,'You need a little more experience for that, $N. Come back when you have gained a few levels.','You need a little more experience for that, $N. Come back when you have gained a few levels.',0),
(2000990112,0,'That guild is not taking new members any more. Your name has not been put on any roll.','That guild is not taking new members any more. Your name has not been put on any roll.',0),
(2000990113,0,'I only keep the rolls for the other side. Speak to a recruiter of your own faction.','I only keep the rolls for the other side. Speak to a recruiter of your own faction.',0),
(2000990114,0,'First decide which side you are on, $N, the Alliance or the Horde. After that a guild will be glad to have you.','First decide which side you are on, $N, the Alliance or the Horde. After that a guild will be glad to have you.',0),
(2000990115,0,'Something went wrong and your name is not on the roll. Please try again in a moment.','Something went wrong and your name is not on the roll. Please try again in a moment.',0),
(2000990116,0,'I put your name on the roll of a guild less than a day ago, $N. Once in 24 hours is the rule, for every guild. Come back when the day has passed.','I put your name on the roll of a guild less than a day ago, $N. Once in 24 hours is the rule, for every guild. Come back when the day has passed.',0),
(2000990117,0,'You have joined a guild twice in the last 24 hours, counting all of your characters, $N. That is the most I can do for one player. Please come back tomorrow.','You have joined a guild twice in the last 24 hours, counting all of your characters, $N. That is the most I can do for one player. Please come back tomorrow.',0);

DELETE FROM `npc_text` WHERE ID BETWEEN 9900101 AND 9900117;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`, `Probability0`, `VerifiedBuild`) VALUES
(9900101,'Welcome, $N. I keep the rolls for a few guilds that are looking for new members.$B$BAnswer a question or two and I will tell you which of them suit you. You decide whether you join, and you can come back whenever you like.','Welcome, $N. I keep the rolls for a few guilds that are looking for new members.$B$BAnswer a question or two and I will tell you which of them suit you. You decide whether you join, and you can come back whenever you like.',2000990101,0,1,0),
(9900102,'What would you like to do in a guild?','What would you like to do in a guild?',2000990102,0,1,0),
(9900103,'The members of a guild can be bots or other players. Would you like to meet other players there?','The members of a guild can be bots or other players. Would you like to meet other players there?',2000990103,0,1,0),
(9900104,'And how often do you play?','And how often do you play?',2000990104,0,1,0),
(9900105,'These guilds suit you. Which one would you like to join?','These guilds suit you. Which one would you like to join?',2000990105,0,1,0),
(9900106,'I will be honest with you: none of the guilds that suit you has any other players yet. You would be the first.$B$BThese are the ones I can offer.','I will be honest with you: none of the guilds that suit you has any other players yet. You would be the first.$B$BThese are the ones I can offer.',2000990106,0,1,0),
(9900107,'A fine choice. Shall I put your name on the roll?','A fine choice. Shall I put your name on the roll?',2000990107,0,1,0),
(9900108,'Done. Your name is on the roll. Say hello in guild chat, and good luck out there, $N.','Done. Your name is on the roll. Say hello in guild chat, and good luck out there, $N.',2000990108,0,1,0),
(9900109,'You already have a guild, $N. If you ever leave it, come and see me.','You already have a guild, $N. If you ever leave it, come and see me.',2000990109,0,1,0),
(9900110,'None of the guilds is taking new members at the moment. Please come back another time.','None of the guilds is taking new members at the moment. Please come back another time.',2000990110,0,1,0),
(9900111,'You need a little more experience for that, $N. Come back when you have gained a few levels.','You need a little more experience for that, $N. Come back when you have gained a few levels.',2000990111,0,1,0),
(9900112,'That guild is not taking new members any more. Your name has not been put on any roll.','That guild is not taking new members any more. Your name has not been put on any roll.',2000990112,0,1,0),
(9900113,'I only keep the rolls for the other side. Speak to a recruiter of your own faction.','I only keep the rolls for the other side. Speak to a recruiter of your own faction.',2000990113,0,1,0),
(9900114,'First decide which side you are on, $N, the Alliance or the Horde. After that a guild will be glad to have you.','First decide which side you are on, $N, the Alliance or the Horde. After that a guild will be glad to have you.',2000990114,0,1,0),
(9900115,'Something went wrong and your name is not on the roll. Please try again in a moment.','Something went wrong and your name is not on the roll. Please try again in a moment.',2000990115,0,1,0),
(9900116,'I put your name on the roll of a guild less than a day ago, $N. Once in 24 hours is the rule, for every guild. Come back when the day has passed.','I put your name on the roll of a guild less than a day ago, $N. Once in 24 hours is the rule, for every guild. Come back when the day has passed.',2000990116,0,1,0),
(9900117,'You have joined a guild twice in the last 24 hours, counting all of your characters, $N. That is the most I can do for one player. Please come back tomorrow.','You have joined a guild twice in the last 24 hours, counting all of your characters, $N. That is the most I can do for one player. Please come back tomorrow.',2000990117,0,1,0);

DELETE FROM `creature` WHERE id IN (990014,990015);
-- The last four stand at the end of the starting zones with their own map or a choice of sides. Each is halfway between
-- two fixed points on the same floor, so that the height comes from the data:
--   Gilneas: the Howling Oak in Darnassus, where quest 28517 ends (Genn Greymane 48736 and Gwen Armstead 48735)
--   Death Knight and Alliance pandaren: Stormwind Keep, where quests 13188 and 30987 end (Stormwind Royal Guards
--     1756 at -8390.06 241.52 155.43 and -8388.81 254.20 155.43)
--   goblins: Bladefist Bay, where quest 25266 ends (Kor'kron Loyalist 39609 and the arrival point of spell 74029)
--   Death Knight and Horde pandaren, and the next stop of the goblins: Grommash Hold, where quests 13189, 31012 and
--     25267 end (Zor Lonetree 4047 and Eitrigg 3144)
INSERT INTO `creature` (`id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES
('990014','0','0','0','1','1','0','0','0','0','-8912','-134','81','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990014','0','0','0','1','1','0','0','0','0','-6237','331','383','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990014','0','0','0','1','1','0','0','0','0','-4980','878','274','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990014','1','0','0','1','1','0','0','0','0','10314','832','1326','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990014','530','0','0','1','1','0','0','0','0','-3959','-13931','101','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990015','0','0','0','1','1','0','0','0','0','1703','1707','136','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990015','1','0','0','1','1','0','0','0','0','-2913','-257','59','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990015','1','0','0','1','1','0','0','0','0','-1168','-5264','1','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990015','1','0','0','1','1','0','0','0','0','-616','-4252','39','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990015','530','0','0','1','1','0','0','0','0','10353','-6357','33','0','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990014','1','0','0','1','1','0','0','0','0','10313.55','2444.34','1330.31','3.2','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990014','0','0','0','1','1','0','0','0','0','-8389.44','247.86','155.43','5.75','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990015','1','0','0','1','1','0','0','0','0','1466.32','-5011.53','11.84','5.98','300','0','0','0','1','0','0','0','0','0','0','0','','0','0'),
('990015','1','0','0','1','1','0','0','0','0','1644.4','-4357.39','26.85','0.57','300','0','0','0','1','0','0','0','0','0','0','0','','0','0');
