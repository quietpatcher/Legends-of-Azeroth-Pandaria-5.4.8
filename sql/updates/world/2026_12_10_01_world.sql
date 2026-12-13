-- DB/Quest: guild recruiters (990014 Alliance, 990015 Horde) with quests 99104/99105 in the ten simple-map starting zones; the quest turn-in adds the player to the faction guild via the custom_guild_recruiter script.
-- Entities: creature_template 990014 (clone of 4974) and 990015 (clone of 3370), quests 99104 (races 1101) and 99105 (races 690), guilds 2 (Lions of Northshire) and 11 (Darkspear Tidecallers), ten creature spawns.
-- Rollback:
--   DELETE FROM `creature` WHERE `id` IN (990014,990015);
--   DELETE FROM `creature_queststarter` WHERE `id` IN (990014,990015);
--   DELETE FROM `creature_questender` WHERE `id` IN (990014,990015);
--   DELETE FROM `quest_template_addon` WHERE `ID` IN (99104,99105);
--   DELETE FROM `quest_template` WHERE `ID` IN (99104,99105);
--   DELETE FROM `creature_template_model` WHERE `CreatureID` IN (990014,990015);
--   DELETE FROM `creature_template` WHERE `entry` IN (990014,990015);
-- Source: owner design (to-do 248); no retail source, this is a custom feature. Start coordinates come from playercreateinfo (+3 yd); guild ids and template models read from the database.
DELETE FROM `creature` WHERE `id` IN (990014,990015);
DELETE FROM `creature_queststarter` WHERE `id` IN (990014,990015);
DELETE FROM `creature_questender` WHERE `id` IN (990014,990015);
DELETE FROM `quest_template_addon` WHERE `ID` IN (99104,99105);
DELETE FROM `quest_template` WHERE `ID` IN (99104,99105);
DELETE FROM `creature_template_model` WHERE `CreatureID` IN (990014,990015);
DELETE FROM `creature_template` WHERE `entry` IN (990014,990015);
-- creatures: clone of the faction guild-master templates (model, faction, gossip flags kept: 786433 = gossip+questgiver+... ; set to gossip+questgiver 3)
CREATE TEMPORARY TABLE t_ct SELECT * FROM creature_template WHERE entry=4974;
UPDATE t_ct SET entry=990014, name='Guild Recruiter Aldwin', subname='Lions of Northshire', npcflag=3, ScriptName='';
INSERT INTO creature_template SELECT * FROM t_ct; DROP TEMPORARY TABLE t_ct;
CREATE TEMPORARY TABLE t_ct SELECT * FROM creature_template WHERE entry=3370;
UPDATE t_ct SET entry=990015, name='Guild Recruiter Urtrun', subname='Darkspear Tidecallers', npcflag=3, ScriptName='';
INSERT INTO creature_template SELECT * FROM t_ct; DROP TEMPORARY TABLE t_ct;
INSERT INTO creature_template_model (CreatureID,Idx,CreatureDisplayID,DisplayScale,Probability,VerifiedBuild)
 SELECT 990014,Idx,CreatureDisplayID,DisplayScale,Probability,VerifiedBuild FROM creature_template_model WHERE CreatureID=4974;
INSERT INTO creature_template_model (CreatureID,Idx,CreatureDisplayID,DisplayScale,Probability,VerifiedBuild)
 SELECT 990015,Idx,CreatureDisplayID,DisplayScale,Probability,VerifiedBuild FROM creature_template_model WHERE CreatureID=3370;
-- quests: copy of custom quest 99103 (valid column set), then overwritten
CREATE TEMPORARY TABLE t_q SELECT * FROM quest_template WHERE ID=99103;
UPDATE t_q SET ID=99104, AllowableRaces=1101, MinLevel=1, QuestLevel=1, Flags=0, RewardSkillLineID=0, RewardNumSkillUps=0, QuestSortID=0,
  LogTitle='Join the Lions of Northshire', LogDescription='Speak to the recruiter again to join the guild Lions of Northshire.',
  QuestDescription='Adventuring is easier with friends. The Lions of Northshire welcome every new hero. Say the word and your name goes on the roll.',
  QuestCompletionLog='Return to the guild recruiter.';
INSERT INTO quest_template SELECT * FROM t_q; DROP TEMPORARY TABLE t_q;
CREATE TEMPORARY TABLE t_q SELECT * FROM quest_template WHERE ID=99103;
UPDATE t_q SET ID=99105, AllowableRaces=690, MinLevel=1, QuestLevel=1, Flags=0, RewardSkillLineID=0, RewardNumSkillUps=0, QuestSortID=0,
  LogTitle='Join the Darkspear Tidecallers', LogDescription='Speak to the recruiter again to join the guild Darkspear Tidecallers.',
  QuestDescription='Adventuring is easier with friends. The Darkspear Tidecallers welcome every new hero. Say the word and your name goes on the roll.',
  QuestCompletionLog='Return to the guild recruiter.';
INSERT INTO quest_template SELECT * FROM t_q; DROP TEMPORARY TABLE t_q;
-- the 99103 addon row has skill requirements; give ours none
INSERT INTO quest_template_addon (ID,ScriptName) VALUES (99104,''),(99105,'');
INSERT INTO creature_queststarter (id,quest) VALUES (990014,99104),(990015,99105);
INSERT INTO creature_questender   (id,quest) VALUES (990014,99104),(990015,99105);
-- spawns: 10 simple-map start zones (human, dwarf, night elf, gnome, draenei | orc, undead, tauren, troll, blood elf), +3 yd offset from playercreateinfo; Z must be checked on dev (.go xyz) before keeping
INSERT INTO creature (id,map,spawnMask,position_x,position_y,position_z,orientation,spawntimesecs,wander_distance,MovementType) VALUES
(990014,0,1,-8912,-134,81,0,300,0,0),(990014,0,1,-6237,331,383,0,300,0,0),(990014,1,1,10314,832,1326,0,300,0,0),
(990014,0,1,-4980,878,274,0,300,0,0),(990014,530,1,-3959,-13931,101,0,300,0,0),
(990015,1,1,-616,-4252,39,0,300,0,0),(990015,0,1,1703,1707,136,0,300,0,0),(990015,1,1,-2913,-257,59,0,300,0,0),
(990015,1,1,-1168,-5264,1,0,300,0,0),(990015,530,1,10353,-6357,33,0,300,0,0);
