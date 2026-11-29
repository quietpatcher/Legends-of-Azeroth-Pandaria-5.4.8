-- Quest integrity: creature_template 67534 Zino "The Shredder" Quickchop (Krasarang Wilds, Landfall): ender of quests 32138 and 32139
-- (starter of 32139 per Wowhead) but npcflag 0, so the quest cannot be offered/turned in. Questgiver flag (2) added.
-- Source: Wowhead MoP Classic npc 67534 (Starts: Stacked!, Ends: 2 quests) and quest 32138/32139 pages; ref_sf npcflag 2 with starter 32139 and ender 32138/32139.
-- Rollback: rollback_2026_11_26_79_world.sql

UPDATE `creature_template` SET `npcflag` = `npcflag` | 2 WHERE `entry` = 67534;
