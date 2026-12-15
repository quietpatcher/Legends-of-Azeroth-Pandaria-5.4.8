-- Rollback of 2026_12_19_24_world.sql (values read from world on dev before the update).
DELETE FROM `spell_area` WHERE `spell`='49417' AND `area`='5565' AND `quest_start`='0' AND `aura_spell`='-87589' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87403' AND `area`='5564' AND `quest_start`='0' AND `aura_spell`='-87262' AND `racemask`='0' AND `gender`='2';
REPLACE INTO `spell_area` (`spell`,`area`,`quest_start`,`quest_end`,`aura_spell`,`racemask`,`gender`,`autocast`,`quest_start_status`,`quest_end_status`) VALUES ('49417','5564','0','27828','0','0','2','1','64','1');
REPLACE INTO `spell_area` (`spell`,`area`,`quest_start`,`quest_end`,`aura_spell`,`racemask`,`gender`,`autocast`,`quest_start_status`,`quest_end_status`) VALUES ('49417','5564','27829','0','0','0','2','1','66','11');
REPLACE INTO `spell_area` (`spell`,`area`,`quest_start`,`quest_end`,`aura_spell`,`racemask`,`gender`,`autocast`,`quest_start_status`,`quest_end_status`) VALUES ('49417','5565','0','27891','0','0','2','1','64','1');
REPLACE INTO `spell_area` (`spell`,`area`,`quest_start`,`quest_end`,`aura_spell`,`racemask`,`gender`,`autocast`,`quest_start_status`,`quest_end_status`) VALUES ('49417','5565','27894','0','0','0','2','1','66','11');
