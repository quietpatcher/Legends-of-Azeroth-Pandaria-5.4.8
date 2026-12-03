-- Kezan Goblin-only quests and Celestial challenge/trial quest givers.
-- (a) Fourth and Goal (24503, 28414) and The Keys to the Hot Rod (28606, 28607) had no Goblin-only race mask, so other races were offered them;
--     the neighbouring Kezan quests (e.g. 24488, 24502) are already Goblin-only (256). Before: 24503=33555378, 28414=768, 28606=0, 28607=33555378.
-- (b) Challenge At The Temple of the Red Crane (31378 Alliance, 31379 Horde) and Trial At The Temple of the White Tiger (31380 Alliance, 31381 Horde)
--     had no quest giver and no quest ender, so they could not be accepted. Sage Whiteheart 64032 (Alliance) and Sage Lotusbloom 64001 (Horde) start them;
--     Challenge ends at Thelonius 60506, Trial ends at Xuen 60968. All four NPCs are spawned in 5.4.8 and have the quest-giver npcflag (2).
-- Source: Wowhead quest 24503, 28414, 28606, 28607 (Race: Goblin) and quest 31378, 31379 (Start Sage Whiteheart / Sage Lotusbloom, End Thelonius);
--         Warcraft Wiki "Quest:Fourth and Goal" and "Quest:The Keys to the Hot Rod" (Race Goblin, patch 4.0.3a),
--         "Quest:Challenge At The Temple of the Red Crane" and "Quest:Trial At The Temple of the White Tiger" (start Sage Whiteheart, end Thelonius / Xuen, patch 5.0.4).
--         The Trial quests (31380, 31381) rest on the wiki page only.
-- Rollback:
--   UPDATE `quest_template` SET `AllowableRaces`=33555378 WHERE `ID` IN (24503,28607);
--   UPDATE `quest_template` SET `AllowableRaces`=768 WHERE `ID`=28414;
--   UPDATE `quest_template` SET `AllowableRaces`=0 WHERE `ID`=28606;
--   DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((64032,31378),(64001,31379),(64032,31380),(64001,31381));
--   DELETE FROM `creature_questender` WHERE (`id`,`quest`) IN ((60506,31378),(60506,31379),(60968,31380),(60968,31381));
UPDATE `quest_template` SET `AllowableRaces`=256 WHERE `ID` IN (24503,28414,28606,28607);

DELETE FROM `creature_queststarter` WHERE `quest` IN (31378,31379,31380,31381);
INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES (64032,31378),(64001,31379),(64032,31380),(64001,31381);
DELETE FROM `creature_questender` WHERE `quest` IN (31378,31379,31380,31381);
INSERT INTO `creature_questender` (`id`,`quest`) VALUES (60506,31378),(60506,31379),(60968,31380),(60968,31381);
