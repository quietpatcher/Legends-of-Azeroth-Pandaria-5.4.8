-- Pet tamers: the 51 pet tamer NPCs with a team get the gossip and quest giver flags and the script that offers the pet battle
-- ("Think you can take me in a pet battle?  Let's fight!", BroadcastText 62660) while the player has an open "Defeat <tamer>" objective.
-- Rollback: rollback_2026_11_29_51_world.sql
--   UPDATE `creature_template` SET `ScriptName`='' and `npcflag` back to the old value: 0 for 22 entries, 2 for 21, 3 (unchanged) for 8; lists in the rollback file.
-- Source: LegionCore 7.3.5 world creature_template: npcflag 3 (gossip + quest giver) and a pet battle script on every tamer; the tamers of Pandaria
--   already have npcflag 3 here. Wowhead MoP Classic: each tamer starts and ends its own daily quest (quest giver) and is fought by talking to him.
--   The option text is BroadcastText 62660 of the 5.4.8 client data.
UPDATE `creature_template` SET `npcflag`=`npcflag`|3, `ScriptName`='npc_pet_battle_tamer' WHERE `entry` IN (63194,64330,65648,65651,65655,65656,66126,66135,66136,66137,66352,66372,66412,66422,66436,66442,66452,66466,66478,66512,66515,66518,66520,66522,66550,66551,66552,66553,66557,66635,66636,66638,66639,66675,66730,66733,66734,66738,66739,66741,66815,66819,66822,66824,66918,67370,68462,68463,68464,68465,73626);
