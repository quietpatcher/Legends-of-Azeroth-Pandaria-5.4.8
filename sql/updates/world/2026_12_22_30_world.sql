-- Quest 31200 Fumigation (Shado-Pan daily): no reputation, wrong XP, open from level 1, only for humans and orcs.
-- Before: faction 0/0/0, RewardXPDifficulty 255, AllowableRaces 3, MinLevel 1.
-- After: 250 reputation with Shado-Pan (faction 1270), XP difficulty 5, all races, level 90, like the sister dailies.
-- Source: wowhead.com/mop-classic/quest=31200 (Side: Both, Requires level 90, 236,000 XP, 250 Shado-Pan);
--         QuestXP.dbc level 90 difficulty 5 = 236000; ref_sf quest_template 31200.
-- Loaded at the next worldserver restart.
-- Rollback: UPDATE quest_template SET RewardFactionID1=0, RewardFactionValue1=0, RewardFactionOverride1=0, RewardXPDifficulty=255, AllowableRaces=3, MinLevel=1 WHERE ID=31200;
UPDATE quest_template SET RewardFactionID1=1270, RewardFactionValue1=5, RewardFactionOverride1=25000, RewardXPDifficulty=5, AllowableRaces=0, MinLevel=90 WHERE ID=31200;
