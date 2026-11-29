-- Rollback:
--   DELETE FROM `spell_area` WHERE `spell`=73607 AND `area`=4720;
-- Source: 5.4.8 SpellMisc.dbc / SpellDuration.dbc: aura 73607 (periodic trigger of 73631, period 1 s) lasts 1 second and is not death persistent,
--   so the copy started by the reward spell 73604 of quest 25110 ticks only once. Legion 7.3.5 world database, spell_area: spell 73607, area 4720
--   (The Lost Isles), quest_start 25110 (rewarded), quest_end 25184 (until complete or rewarded), autocast. The zone casts the aura again at
--   login, after a resurrection and at quest updates; near Assistant Greely 38124 the dummy 73631 then brings the personal Assistant Greely 39199 back.
-- quest_end_status 9 = allowed while quest 25184 Wild Mine Cart Ride is not taken or incomplete (same pair and mask as the existing row of 73616).
DELETE FROM `spell_area` WHERE `spell`=73607 AND `area`=4720;
INSERT INTO `spell_area` (`spell`,`area`,`quest_start`,`quest_end`,`aura_spell`,`racemask`,`gender`,`autocast`,`quest_start_status`,`quest_end_status`) VALUES
(73607,4720,25110,25184,0,0,2,1,64,9);
