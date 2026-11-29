-- Guild reward vendors in the capital cities: Alliance city vendors 51495 Ironforge, 51504 Darnassus, 51501 Exodar and Horde 51496 Undercity, 51503 Thunder Bluff,
--   51502 Silvermoon lacked the guild-reward items their faction twin (Shay Pressler 46602 / Goram 46572, same template pattern) sells:
--   faction Cloak of Coordination (65360 A, 65274 H; item_template FlagsExtra&3 = 2 / 1), Guild Vault Voucher (68136 A / 62287 H, the pairing
--   Shay/Goram use) and Lil' Tarecgosa 71033. Source: ref_cpp npc_vendor (all 14 guild vendors sell all five, slot 0, ExtendedCost 0, type 1);
--   Wowhead MoP Classic npc 51495/51504 sell lists (cloak, voucher, Tarecgosa). Items exist in 18414 data (item_template). Wowhead is an
--   indication only (Classic page merges both factions); no 5.4.8 sniff.
-- Rollback: DELETE FROM `npc_vendor` WHERE (`entry` IN (51495, 51504, 51501) AND `item` IN (65360, 68136, 71033)) OR (`entry` IN (51496, 51502) AND `item` IN (65274, 62287, 71033)) OR (`entry` = 51503 AND `item` IN (65274, 62287));

DELETE FROM `npc_vendor` WHERE (`entry` IN (51495, 51504, 51501) AND `item` IN (65360, 68136, 71033))
   OR (`entry` IN (51496, 51502) AND `item` IN (65274, 62287, 71033))
   OR (`entry` = 51503 AND `item` IN (65274, 62287));
INSERT INTO `npc_vendor` (`entry`, `slot`, `item`, `maxcount`, `incrtime`, `ExtendedCost`, `type`) VALUES
(51495, 0, 65360, 0, 0, 0, 1), (51495, 0, 68136, 0, 0, 0, 1), (51495, 0, 71033, 0, 0, 0, 1),
(51504, 0, 65360, 0, 0, 0, 1), (51504, 0, 68136, 0, 0, 0, 1), (51504, 0, 71033, 0, 0, 0, 1),
(51501, 0, 65360, 0, 0, 0, 1), (51501, 0, 68136, 0, 0, 0, 1), (51501, 0, 71033, 0, 0, 0, 1),
(51496, 0, 65274, 0, 0, 0, 1), (51496, 0, 62287, 0, 0, 0, 1), (51496, 0, 71033, 0, 0, 0, 1),
(51503, 0, 65274, 0, 0, 0, 1), (51503, 0, 62287, 0, 0, 0, 1),
(51502, 0, 65274, 0, 0, 0, 1), (51502, 0, 62287, 0, 0, 0, 1), (51502, 0, 71033, 0, 0, 0, 1);
