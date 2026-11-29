-- Hostile faction 14 on Lor'themar Theron's Blood Knight escort (Isle of Thunder camp): they attack Horde players next to the friendly Lor'themar (68370, faction 35).
-- Entries: 68384 Aenea <Blood Knight>, 68431 Blood Knight (npcflag 0, no quest/vendor rows): faction 14 -> 35 (friendly to all).
-- Source: Legion 7.3.5 world dump (both entries faction 35, same camp as 68370 which is 35); 5.4.8 client FactionTemplate 35 exists and is friendly to all.
-- Rollback: rollback_2026_11_27_83_world.sql
UPDATE creature_template SET faction = 35 WHERE entry IN (68384,68431) AND faction = 14;
