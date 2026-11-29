-- Hostile faction 14 on friendly NPCs: restore the friendly faction template (only entries proven on the player path).
-- Entries: 68084, 68370 Lor'themar Theron; 68462, 68463, 68465 Pandaren spirits (35, friendly to all). Quest givers / vendors with a hostile
-- all-monster faction template cannot be used by players.
-- Source: 5.4.8 client FactionTemplate (id 35 exists, friendly to all; 14 is the all-hostile monster template), Legion 7.3.5 world dump creature_template
-- (faction 35 for these entries), ref_sf for the Pandaren spirits (35).
-- Rollback: rollback_2026_11_27_82_world.sql

UPDATE `creature_template` SET `faction` = 35 WHERE `entry` IN (68084,68370,68462,68463,68465) AND `faction` = 14;
