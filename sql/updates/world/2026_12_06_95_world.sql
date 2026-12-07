-- DB/Quests: Goblin Lost Isles: "The Fastest Way to His Heart" (25202) opens together with the other quests that follow
-- "Shredder Shutdown" (25200) and "The Ultimate Footbomb Uniform" (25201).
-- Rollback:
--   UPDATE `quest_template_addon` SET `PrevQuestID`=25184 WHERE `ID`=25202;
-- Source: Wow-Pro goblin guide "Kezan & the Lost Isles" (25202, 25203 and 25204 all require 25201 and 25200); ding85.com goblin
--   leveling guide (hand in both lumber yard quests, then pick up "Release the Valves" and the quest about Chip, male or female).
--   Comparison only: LegionCore 7.3.5 world database has PrevQuestID 25200 on 25202. 25200 and 25201 share the each-from-all
--   group -25200, so PrevQuestID 25200 requires both, as already happens for the male quest 25203.
-- Not confirmed: not replayed with a female character.
UPDATE `quest_template_addon` SET `PrevQuestID`=25200 WHERE `ID`=25202;
