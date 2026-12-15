-- Spawned quests that could not be accepted: they required an unobtainable quest, or their previous quest had no starter.
-- Loaded at the next worldserver restart (quest templates are not reloaded while players or bots are online).
--
-- Quest 7141 The Battle of Alterac: 7221 (no longer available) NextQuestID cleared.
--   Source: wowhead.com/quest=7221 (no longer available), warcraft.wiki.gg/wiki/The_Battle_of_Alterac (no Previous).
-- Quest 7142 The Battle for Alterac: 7222 (no longer available) NextQuestID cleared.
--   Source: wowhead.com/quest=7222 (no longer available), warcraft.wiki.gg/wiki/The_Battle_for_Alterac.
-- Quest 7162 Proving Grounds: 7261 (obsolete) -> none, like the Horde quest 7161.
--   Source: wowhead.com/quest=7261 (obsolete), wowhead.com/quest=7162 (no series).
-- Quest 24573 Honoring the Dead: 24568 To the Walls! (never left the Cataclysm beta) -> none; 24568 NextQuestID cleared.
--   Source: warcraft.wiki.gg/wiki/To_the_Walls!, wowhead.com/quest=24568 (no longer available).
-- Quest 24740 Volcanic Activity: 24739 (obsolete) NextQuestID cleared.
--   Source: wowhead.com/quest=24739 (obsolete), warcraft.wiki.gg/wiki/Volcanic_Activity (only a breadcrumb before it).
-- Quest 25021 Blood to Thrive: 27081 (deprecated) NextQuestID cleared.
--   Source: wowhead.com/quest=27081 (obsolete), wowhead.com/quest=25021 (first in series).
-- Quest 5581 Portals of the Legion: 5381 (obsolete) NextQuestID cleared.
--   Source: wowhead.com/quest=5381 (obsolete), wowhead.com/quest=5581; ref_cpp, ref_sf.
-- Quests 30650, 30655 Pandaren Prisoners: 30596 / 30615 A Zandalari Troll? (never left the MoP beta) -> 31252 Back to
--   Westwind Rest / 31253 Back to Eastwind Rest; NextQuestID of 30596 / 30615 cleared.
--   Source: warcraft.wiki.gg/wiki/A_Zandalari_Troll%3F (beta only), /wiki/Pandaren_Prisoners_(Alliance) and (Horde)
--   (Previous), /wiki/Back_to_Westwind_Rest and /wiki/Back_to_Eastwind_Rest (Next: Pandaren Prisoners).
-- Quest 32730 Ihgaluk Crag (opens 32204 The Skumblade Threat): it had no starter and no ender. Magister Hathorel 67663
--   starts it, Archmage Aethas Sunreaver 67660 ends it. Offered only on a Horde PvE day (daily 32259), like 32204 and
--   like the Alliance quest 32732 with 32260.
--   Source: wowhead.com/mop-classic/quest=32730 (Start, End); ref_sf (starter, ender).
--
-- Rollback:
--   UPDATE quest_template_addon SET NextQuestID=7141 WHERE ID=7221;
--   UPDATE quest_template_addon SET NextQuestID=7142 WHERE ID=7222;
--   UPDATE quest_template_addon SET PrevQuestID=7261 WHERE ID=7162;
--   UPDATE quest_template_addon SET PrevQuestID=24568 WHERE ID=24573;
--   UPDATE quest_template_addon SET NextQuestID=24573 WHERE ID=24568;
--   UPDATE quest_template_addon SET NextQuestID=24740 WHERE ID=24739;
--   UPDATE quest_template_addon SET NextQuestID=25021 WHERE ID=27081;
--   UPDATE quest_template_addon SET NextQuestID=5581 WHERE ID=5381;
--   UPDATE quest_template_addon SET PrevQuestID=30596 WHERE ID=30650;
--   UPDATE quest_template_addon SET NextQuestID=30650 WHERE ID=30596;
--   UPDATE quest_template_addon SET PrevQuestID=30615 WHERE ID=30655;
--   UPDATE quest_template_addon SET NextQuestID=30655 WHERE ID=30615;
--   DELETE FROM creature_queststarter WHERE id=67663 AND quest=32730;
--   DELETE FROM creature_questender WHERE id=67660 AND quest=32730;
--   DELETE FROM conditions WHERE SourceTypeOrReferenceId=19 AND SourceEntry=32730;

UPDATE quest_template_addon SET NextQuestID=0 WHERE ID IN (7221,7222,24568,24739,27081,5381,30596,30615);
UPDATE quest_template_addon SET PrevQuestID=0 WHERE ID IN (7162,24573);
UPDATE quest_template_addon SET PrevQuestID=31252 WHERE ID=30650;
UPDATE quest_template_addon SET PrevQuestID=31253 WHERE ID=30655;

DELETE FROM creature_queststarter WHERE id=67663 AND quest=32730;
INSERT INTO creature_queststarter (id, quest) VALUES (67663, 32730);
DELETE FROM creature_questender WHERE id=67660 AND quest=32730;
INSERT INTO creature_questender (id, quest) VALUES (67660, 32730);
DELETE FROM conditions WHERE SourceTypeOrReferenceId=19 AND SourceEntry=32730;
INSERT INTO conditions (SourceTypeOrReferenceId, SourceEntry, ConditionTypeOrReference, ConditionValue1) VALUES (19, 32730, 43, 32259);
