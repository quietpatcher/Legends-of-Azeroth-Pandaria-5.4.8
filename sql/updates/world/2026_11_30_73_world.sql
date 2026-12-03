-- Rollback: DELETE FROM `smart_scripts` WHERE `entryorguid`=52557 AND `source_type`=0 AND `id` IN (1,2,3); DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceEntry`=52557 AND `SourceId`=0 AND `SourceGroup` IN (2,3,4);
-- Source: quest 29197 Caught Unawares objectives (credit 52906 "Kill elementals near Elderlimb", 52907 "near Thisalee", 52903 "near Tholo and Anren", 6 each);
-- 5.4.8 Spell.dbc area auras 97890 Protecting Elderlimb, 98613 Protecting Thisalee, 98614 Protecting Tholo and Anren ("Protecting <druid> from marauding fire
-- elementals"), which the Cataclysm 4.3.4 sniff puts on a bunny or combat circle next to each druid in phase 431; Wowhead quest 29197 comment (4.1): a warning
-- appeared near Tholo and Anren and the quest completed by killing the elementals nearby. The credit spell itself is server-side (not in the client), so the
-- credit is given here on the death of a Raging Invader 52557 when the killer carries the matching aura; the loot recipient and group get the credit.
-- Row 0 of 52557 (existing combat spell) is not touched.
DELETE FROM `smart_scripts` WHERE `entryorguid`=52557 AND `source_type`=0 AND `id` IN (1,2,3);
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(52557,0,1,0,6,0,100,0,0,0,0,0,0,33,52906,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Raging Invader - On Death - Quest Credit ''Kill elementals near Elderlimb'' (killer has Protecting Elderlimb)'),
(52557,0,2,0,6,0,100,0,0,0,0,0,0,33,52907,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Raging Invader - On Death - Quest Credit ''Kill elementals near Thisalee'' (killer has Protecting Thisalee)'),
(52557,0,3,0,6,0,100,0,0,0,0,0,0,33,52903,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Raging Invader - On Death - Quest Credit ''Kill elementals near Tholo and Anren'' (killer has Protecting Tholo and Anren)');
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceEntry`=52557 AND `SourceId`=0 AND `SourceGroup` IN (2,3,4);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(22,2,52557,0,0,1,0,97890,0,0,0,0,0,'','Raging Invader - credit near Elderlimb only if the killer has aura 97890 Protecting Elderlimb'),
(22,3,52557,0,0,1,0,98613,0,0,0,0,0,'','Raging Invader - credit near Thisalee only if the killer has aura 98613 Protecting Thisalee'),
(22,4,52557,0,0,1,0,98614,0,0,0,0,0,'','Raging Invader - credit near Tholo and Anren only if the killer has aura 98614 Protecting Tholo and Anren');
