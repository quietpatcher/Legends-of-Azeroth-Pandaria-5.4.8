-- Rollback: rollback_2026_11_26_78_world.sql (unit_flags back to 0 for 67536, 67537, 67542, 67562).
-- Source: ref_sf creature_template unit_flags 33536 (0x8300 = 0x8000 + IMMUNE_TO_PC 0x100 + IMMUNE_TO_NPC 0x200) for the four Dominance Offensive hub quest givers;
--         ref_sf has the same flags on 670 quest givers, world already has 677 givers with exactly 33536 (standard retail quest-giver pattern).
-- Why: phase-4 Alliance units (SI:7 Saboteur, faction 11) and Polluted Viseclaw kill Sezik (unit_flags 0) at the hub; IMMUNE_TO_NPC stops that.
UPDATE `creature_template` SET `unit_flags` = 33536 WHERE `entry` IN (67536, 67537, 67542, 67562) AND `unit_flags` = 0;
