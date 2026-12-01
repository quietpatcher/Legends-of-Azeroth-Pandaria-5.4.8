-- 2026_11_29_92_world.sql
-- Western Plaguelands, Andorhal: two source-confirmed data fixes, no core change needed.
-- Ported from 1LineAtaTime commits 72d863ae and 44f22c5f.
-- Source: TDB 4.3.4 (build 15595) world data; details per block.
-- Rollback: 2026_11_29_92_world_rollback.sql (restores the values listed as "Before" in each block).
-- Repeatable: plain UPDATEs to fixed values.

-- ===== 1. Quest: offer the first battle for Andorhal quests only after The Endless Flow (72d863ae)
-- Horde: Scholomancer 26924, Araj the Summoner 26925, Brute Strength 27117 follow The Endless Flow 26922.
-- Alliance: Scholomancer 27162, Brute Strength 27163 follow The Endless Flow 27161.
-- Source: TDB 4.3.4 quest_template: PrevQuestId 26922 on 26924/26925/27117 and 27161 on 27162/27163.
-- Before: PrevQuestID 0 on all five, so the quests were offered before The Endless Flow was done.
UPDATE `quest_template_addon` SET `PrevQuestID`=26922 WHERE `ID` IN (26924,26925,27117);
UPDATE `quest_template_addon` SET `PrevQuestID`=27161 WHERE `ID` IN (27162,27163);

-- ===== 2. Creature: Aradne and the Forsaken Troopers of Andorhal on the Undercity faction (44f22c5f)
-- Aradne 45235 and 45246, Forsaken Trooper 45240, 45241, 45242, 45243.
-- Source: TDB 4.3.4 creature_template: faction 68 (Undercity) on all six entries.
-- Before: faction 1801 on all six.
UPDATE `creature_template` SET `faction`=68 WHERE `entry` IN (45235,45240,45241,45242,45243,45246);
