-- Rollback of 2026_12_19_38_world.sql (values read from world on dev before the update).
DELETE FROM `creature` WHERE `guid`='3131000';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='5128' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='5133' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='7517' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='7519' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='7542' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='9961' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='10060' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='10091' AND `lootmode`='REGULAR';
DELETE FROM `creature_loot_template` WHERE `entry`='51018' AND `item`='10202' AND `lootmode`='REGULAR';
DELETE FROM `creature_template` WHERE `entry`='51018';
REPLACE INTO `creature_template` (`entry`,`difficulty_entry_1`,`difficulty_entry_2`,`difficulty_entry_3`,`difficulty_entry_4`,`difficulty_entry_5`,`KillCredit1`,`KillCredit2`,`name`,`femaleName`,`subname`,`IconName`,`gossip_menu_id`,`minlevel`,`maxlevel`,`exp`,`exp_unk`,`faction`,`npcflag`,`npcflag2`,`speed_walk`,`speed_run`,`scale`,`rank`,`dmgschool`,`BaseAttackTime`,`RangeAttackTime`,`unit_class`,`unit_flags`,`unit_flags2`,`dynamicflags`,`family`,`trainer_type`,`trainer_class`,`trainer_race`,`type`,`type_flags`,`type_flags2`,`lootid`,`pickpocketloot`,`skinloot`,`resistance1`,`resistance2`,`resistance3`,`resistance4`,`resistance5`,`resistance6`,`spell1`,`spell2`,`spell3`,`spell4`,`spell5`,`spell6`,`spell7`,`spell8`,`PetSpellDataId`,`VehicleId`,`mingold`,`maxgold`,`AIName`,`MovementType`,`HoverHeight`,`Health_mod`,`Mana_mod`,`Mana_mod_extra`,`Armor_mod`,`RacialLeader`,`questItem1`,`questItem2`,`questItem3`,`questItem4`,`questItem5`,`questItem6`,`movementId`,`RegenHealth`,`VignetteID`,`TrackingQuestID`,`mechanic_immune_mask`,`flags_extra`,`ScriptName`,`VerifiedBuild`) VALUES ('51018','0','0','0','0','0','0','0','Zormus','0','','','0','1','1','0','0','35','0','0',1,1.1428600549697876,1,'4','0','2000','2000','1','0','2048','0','32','0','0','0','1','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','','0',1,1,1,1,1,'0','0','0','0','0','0','0','0','1','0','0','0','0','','15595');
