-- Quest "No Escape" (27099, Silverpine Forest): Agatha is the quest giver on Fenris Isle, as in the sniffs (to-do 506, report of 19-11-2026).
-- What a player sees today: after Rise, Forsaken the quest can only be taken from Lady Sylvanas Windrunner (44365) at Forsaken High
--   Command; Agatha (44951), who follows the player on Fenris Isle, offers nothing.
-- Cause: Agatha has no quest giver flag and no creature_queststarter row. The sniff-based references (ref_cpp and ref_sf) both have
--   npcflag 2 (quest giver) on Agatha 44951 and the row (44951, 27099) next to the one of Lady Sylvanas (44365, 27099).
-- Checked: the quest has QUEST_FLAGS_AUTO_ACCEPT (0x80000, same value in the references), so it is added when its dialog opens; the
--   Accept button of that dialog does nothing more (Quest::IsAutoAccept paths in QuestHandler.cpp and Player.cpp). That
--   is the 5.4.8 behaviour and needs no change. Agatha 44951 has no gossip menu, no smart script and no other quest relation; her C++
--   script (npc_silverpine_agatha_fenris_isle) has no quest hooks, and the QuestScript quest_silverpine_no_escape starts the bond
--   of the Val'kyr only when the player has none, so taking the quest from her changes nothing else. The ender of the quest stays
--   Lady Sylvanas (44365, same as the references).
-- Change: npcflag of Agatha 44951 becomes 2 (quest giver) and the starter row (44951, 27099) is added.
-- Not changed (internal notes): the choppy flight and the camera zoom of the carry (core / client side).
-- Source: Cataclysm Preservation and SkyFire sniff databases (creature_template.npcflag, creature_queststarter), 19-11-2026;
--   WoW-Pro guide (accept No Escape at 65.10,25.59 on Fenris Isle, where Agatha stands).
-- Rollback (the values and rows before this update):
--   UPDATE `creature_template` SET `npcflag`=0 WHERE `entry`=44951;
--   DELETE FROM `creature_queststarter` WHERE `id`=44951 AND `quest`=27099;

UPDATE `creature_template` SET `npcflag`=2 WHERE `entry`=44951;  -- Agatha (44951), was 0

DELETE FROM `creature_queststarter` WHERE `id`=44951 AND `quest`=27099;
INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES
(44951,27099);  -- Agatha starts No Escape (like Lady Sylvanas 44365)
