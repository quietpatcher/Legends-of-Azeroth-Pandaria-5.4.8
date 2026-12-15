-- Rollback: see the matching rollback script of this update bundle (restores the previous rows).
-- Vendor flag for spawned NPCs that have vendor wares but no vendor flag, and the missing spell list of one blacksmithing trainer (5.4.8).
-- Only NPCs confirmed by an external source; NPCs removed or stripped of their wares before 5.4.8 are intentionally left unchanged.

-- Stable masters (pet supplies). Source: wowhead.com/mop-classic and wowhead.com 'Sells' list of each NPC
--   15722 Squire Leoren Mal'derath
--   16665 Paniar
--   19019 Luftasia
--   26044 Durkot Wolfbrother
--   26377 Squire Percy
--   26504 Soar Hawkfury
--   26944 Soulok Stormfury
--   41893 Gelbin
--   47866 Lois Henderson
--   68993 Fenegan Cobbler
UPDATE `creature_template` SET `npcflag` = `npcflag` | 128 WHERE `entry` IN (15722, 16665, 19019, 26044, 26377, 26504, 26944, 41893, 47866, 68993);

-- Friendship bread vendors and Ashenvale/Brawl'gar vendors. Source: wowhead.com/mop-classic and wowhead.com 'Sells'; warcraft.wiki.gg (34303 added 4.0.3a, 49889 moved in 5.1.0)
--   5173 Alexander Calder
--   5698 Joanna Whitehall
--   34303 Dagrun Ragehammer
--   49889 Bruno Flameretardant
UPDATE `creature_template` SET `npcflag` = `npcflag` | 128 WHERE `entry` IN (5173, 5698, 34303, 49889);

-- Battle Pet Trainers (Marked Flawless Battle-Stone, item 98715, patch 5.3.0). Source: wowhead.com/mop-classic and wowhead.com 'Sells'; warcraft.wiki.gg (added 5.0.4)
--   63014 Marcus Jensen
--   63061 Narzak
--   63067 Naleen
--   63070 Valeena
--   63073 Ansel Fincap
--   63075 Grady Bannson
--   63077 Lehna
--   63080 Jarson Everlong
--   63083 Will Larsons
--   63086 Matty
--   63596 Audrey Burnhep
--   63626 Varzok
UPDATE `creature_template` SET `npcflag` = `npcflag` | 128 WHERE `entry` IN (63014, 63061, 63067, 63070, 63073, 63075, 63077, 63080, 63083, 63086, 63596, 63626);

-- Pandaria vendors. Source: wowhead.com/mop-classic 'Sells', confirmed by wowhead.com and warcraft.wiki.gg (added 5.x)
--   67780 Silent Tosi
--   67976 Tinkmaster Overspark
--   67988 Malley
--   68198 Field Merchant Skevin
--   68363 Quackenbush
--   68364 Paul North
--   68794 Esme Sunshadow
--   68831 Nalley
--   68863 Chief Sapper Glint
--   70319 Supplier Bao
--   70751 Card Trader Ami
--   70752 Card Trader Leila
UPDATE `creature_template` SET `npcflag` = `npcflag` | 128 WHERE `entry` IN (67780, 67976, 67988, 68198, 68363, 68364, 68794, 68831, 68863, 70319, 70751, 70752);

-- Trainer/quest giver NPCs that had no gossip flag: with a second role the client needs the gossip window to reach both.
--   63014 Marcus Jensen
--   63061 Narzak
--   63067 Naleen
--   63070 Valeena
--   63073 Ansel Fincap
--   63075 Grady Bannson
--   63077 Lehna
--   63080 Jarson Everlong
--   63083 Will Larsons
--   63086 Matty
--   63596 Audrey Burnhep
--   63626 Varzok
--   70751 Card Trader Ami
--   70752 Card Trader Leila
UPDATE `creature_template` SET `npcflag` = `npcflag` | 1 WHERE `entry` IN (63014, 63061, 63067, 63070, 63073, 63075, 63077, 63080, 63083, 63086, 63596, 63626, 70751, 70752);

-- Gossip menus with their own options need a vendor option (copy of default menu 0, option 1). Only shown to NPCs with the vendor flag.
-- 5173 Alexander Calder
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 4566 AND `OptionID` = 5;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (4566, 5, 1, 'I want to browse your goods.', 3370, 3, 128);
-- 15722 Squire Leoren Mal'derath
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 6791 AND `OptionID` = 2;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (6791, 2, 1, 'I want to browse your goods.', 3370, 3, 128);
-- 16665 Paniar
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 7451 AND `OptionID` = 2;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (7451, 2, 1, 'I want to browse your goods.', 3370, 3, 128);
-- 19019 Luftasia
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 7889 AND `OptionID` = 4;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (7889, 4, 1, 'I want to browse your goods.', 3370, 3, 128);
-- 26044 Durkot Wolfbrother
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 9212 AND `OptionID` = 3;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (9212, 3, 1, 'I want to browse your goods.', 3370, 3, 128);
-- 26377 Squire Percy
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 9572 AND `OptionID` = 3;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (9572, 3, 1, 'I want to browse your goods.', 3370, 3, 128);
-- 26504 Soar Hawkfury
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 9437 AND `OptionID` = 2;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (9437, 2, 1, 'I want to browse your goods.', 3370, 3, 128);
-- 26944 Soulok Stormfury
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 9576 AND `OptionID` = 2;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`) VALUES (9576, 2, 1, 'I want to browse your goods.', 3370, 3, 128);

-- 7232 Borgus Steelhand, Blacksmithing Trainer: trainer flag but no spells.
-- Source: wowhead.com/mop-classic/npc=7232 'Teaches' (233 recipes, same set as trainer 2836 apart from rank spell ids);
-- warcraft.wiki.gg/wiki/Borgus_Steelhand (general blacksmithing trainer since 4.0.3a). Rows are those of trainer 2836.
DELETE FROM `npc_trainer` WHERE `entry` = 7232;
INSERT INTO `npc_trainer` (`entry`, `spell`, `spellcost`, `reqskill`, `reqskillvalue`, `reqlevel`) VALUES
(7232, 2020, 10, 164, 0, 5),
(7232, 2021, 500, 164, 50, 10),
(7232, 2661, 100, 164, 35, 0),
(7232, 2662, 50, 164, 1, 0),
(7232, 2664, 500, 164, 90, 0),
(7232, 2665, 100, 164, 65, 0),
(7232, 2666, 200, 164, 70, 0),
(7232, 2668, 300, 164, 105, 0),
(7232, 2670, 500, 164, 105, 0),
(7232, 2672, 500, 164, 120, 0),
(7232, 2674, 1000, 164, 125, 0),
(7232, 2675, 1000, 164, 145, 0),
(7232, 2737, 50, 164, 15, 0),
(7232, 2738, 50, 164, 20, 0),
(7232, 2739, 50, 164, 25, 0),
(7232, 2740, 200, 164, 110, 0),
(7232, 2741, 200, 164, 115, 0),
(7232, 2742, 200, 164, 120, 0),
(7232, 3116, 100, 164, 65, 0),
(7232, 3117, 1000, 164, 125, 0),
(7232, 3292, 500, 164, 95, 0),
(7232, 3293, 250, 164, 35, 0),
(7232, 3294, 500, 164, 70, 0),
(7232, 3296, 1000, 164, 130, 0),
(7232, 3319, 50, 164, 20, 0),
(7232, 3320, 100, 164, 25, 0),
(7232, 3323, 100, 164, 40, 0),
(7232, 3324, 200, 164, 45, 0),
(7232, 3326, 250, 164, 75, 0),
(7232, 3328, 500, 164, 110, 0),
(7232, 3331, 500, 164, 130, 0),
(7232, 3333, 1000, 164, 135, 0),
(7232, 3337, 1000, 164, 125, 0),
(7232, 3491, 600, 164, 105, 0),
(7232, 3501, 1000, 164, 165, 0),
(7232, 3502, 1250, 164, 170, 0),
(7232, 3506, 5000, 164, 155, 0),
(7232, 3508, 7500, 164, 180, 0),
(7232, 3539, 5000, 164, 125, 0),
(7232, 6517, 800, 164, 110, 0),
(7232, 7223, 1000, 164, 185, 0),
(7232, 7408, 300, 164, 65, 0),
(7232, 7817, 200, 164, 95, 0),
(7232, 8768, 250, 164, 150, 0),
(7232, 8880, 100, 164, 30, 0),
(7232, 9786, 50000, 164, 200, 35),
(7232, 9916, 2500, 164, 200, 0),
(7232, 9918, 2500, 164, 200, 0),
(7232, 9920, 2500, 164, 200, 0),
(7232, 9921, 2500, 164, 200, 0),
(7232, 9926, 5000, 164, 205, 0),
(7232, 9928, 5000, 164, 205, 0),
(7232, 9931, 5000, 164, 210, 0),
(7232, 9935, 5000, 164, 215, 0),
(7232, 9959, 15000, 164, 230, 0),
(7232, 9961, 15000, 164, 230, 0),
(7232, 9968, 20000, 164, 235, 0),
(7232, 9983, 100, 164, 30, 0),
(7232, 9985, 250, 164, 125, 0),
(7232, 9986, 500, 164, 130, 0),
(7232, 9987, 500, 164, 135, 0),
(7232, 9993, 10000, 164, 210, 0),
(7232, 10001, 15000, 164, 230, 0),
(7232, 15972, 7500, 164, 180, 0),
(7232, 16639, 10000, 164, 250, 0),
(7232, 16640, 10000, 164, 250, 0),
(7232, 16641, 10000, 164, 250, 0),
(7232, 16642, 10000, 164, 250, 0),
(7232, 16643, 10000, 164, 250, 0),
(7232, 16644, 10000, 164, 255, 0),
(7232, 16646, 10000, 164, 265, 0),
(7232, 16647, 10000, 164, 265, 0),
(7232, 16649, 10000, 164, 270, 0),
(7232, 16652, 10000, 164, 280, 0),
(7232, 16653, 10000, 164, 280, 0),
(7232, 16657, 10000, 164, 295, 0),
(7232, 16658, 10000, 164, 295, 0),
(7232, 16662, 12000, 164, 300, 0),
(7232, 16663, 12000, 164, 300, 0),
(7232, 16730, 12000, 164, 300, 0),
(7232, 16969, 15000, 164, 275, 0),
(7232, 16971, 15000, 164, 280, 0),
(7232, 19666, 100, 164, 100, 0),
(7232, 19667, 250, 164, 150, 0),
(7232, 19668, 2500, 164, 200, 0),
(7232, 19669, 10000, 164, 275, 0),
(7232, 29545, 15000, 164, 300, 0),
(7232, 29547, 15000, 164, 305, 0),
(7232, 29548, 20000, 164, 315, 0),
(7232, 29549, 20000, 164, 315, 0),
(7232, 29550, 25000, 164, 325, 0),
(7232, 29551, 15000, 164, 300, 0),
(7232, 29552, 18000, 164, 310, 0),
(7232, 29553, 20000, 164, 315, 0),
(7232, 29556, 22000, 164, 320, 0),
(7232, 29557, 18000, 164, 310, 0),
(7232, 29558, 20000, 164, 315, 0),
(7232, 29565, 22000, 164, 320, 0),
(7232, 29654, 15000, 164, 300, 0),
(7232, 29845, 100000, 164, 275, 50),
(7232, 32284, 25000, 164, 325, 0),
(7232, 34607, 15000, 164, 300, 0),
(7232, 51298, 350000, 164, 350, 65),
(7232, 52567, 30000, 164, 370, 0),
(7232, 52568, 30000, 164, 350, 0),
(7232, 52569, 30000, 164, 350, 0),
(7232, 52570, 30000, 164, 375, 0),
(7232, 52571, 30000, 164, 370, 0),
(7232, 52572, 30000, 164, 360, 0),
(7232, 54550, 30000, 164, 360, 0),
(7232, 54551, 40000, 164, 395, 0),
(7232, 54552, 40000, 164, 400, 0),
(7232, 54553, 40000, 164, 400, 0),
(7232, 54554, 40000, 164, 395, 0),
(7232, 54555, 40000, 164, 405, 0),
(7232, 54556, 40000, 164, 405, 0),
(7232, 54557, 40000, 164, 390, 0),
(7232, 54917, 30000, 164, 375, 0),
(7232, 54918, 30000, 164, 380, 0),
(7232, 54941, 30000, 164, 385, 0),
(7232, 54944, 30000, 164, 385, 0),
(7232, 54945, 35000, 164, 390, 0),
(7232, 54946, 30000, 164, 395, 0),
(7232, 54947, 35000, 164, 395, 0),
(7232, 54948, 30000, 164, 400, 0),
(7232, 54949, 30000, 164, 400, 0),
(7232, 55013, 40000, 164, 390, 0),
(7232, 55014, 35000, 164, 410, 0),
(7232, 55015, 40000, 164, 415, 0),
(7232, 55017, 40000, 164, 410, 0),
(7232, 55055, 40000, 164, 395, 0),
(7232, 55056, 40000, 164, 400, 0),
(7232, 55057, 40000, 164, 405, 0),
(7232, 55058, 45000, 164, 415, 0),
(7232, 55174, 50000, 164, 390, 0),
(7232, 55177, 50000, 164, 395, 0),
(7232, 55179, 50000, 164, 400, 0),
(7232, 55181, 50000, 164, 405, 0),
(7232, 55182, 40000, 164, 410, 0),
(7232, 55185, 45000, 164, 415, 0),
(7232, 55200, 35000, 164, 380, 0),
(7232, 55201, 35000, 164, 380, 0),
(7232, 55203, 35000, 164, 385, 0),
(7232, 55204, 35000, 164, 390, 0),
(7232, 55206, 40000, 164, 405, 0),
(7232, 55298, 45000, 164, 420, 0),
(7232, 55300, 45000, 164, 420, 0),
(7232, 55301, 45000, 164, 420, 0),
(7232, 55302, 45000, 164, 425, 0),
(7232, 55303, 45000, 164, 425, 0),
(7232, 55304, 45000, 164, 425, 0),
(7232, 55305, 45000, 164, 420, 0),
(7232, 55306, 45000, 164, 420, 0),
(7232, 55307, 45000, 164, 420, 0),
(7232, 55308, 45000, 164, 420, 0),
(7232, 55309, 45000, 164, 420, 0),
(7232, 55310, 45000, 164, 425, 0),
(7232, 55311, 45000, 164, 425, 0),
(7232, 55312, 45000, 164, 425, 0),
(7232, 55369, 180000, 164, 440, 0),
(7232, 55370, 150000, 164, 440, 0),
(7232, 55371, 150000, 164, 440, 0),
(7232, 55372, 120000, 164, 440, 0),
(7232, 55373, 120000, 164, 440, 0),
(7232, 55374, 120000, 164, 440, 0),
(7232, 55375, 120000, 164, 440, 0),
(7232, 55376, 120000, 164, 440, 0),
(7232, 55377, 120000, 164, 440, 0),
(7232, 55628, 45000, 164, 400, 0),
(7232, 55641, 45000, 164, 400, 0),
(7232, 55656, 50000, 164, 415, 0),
(7232, 55834, 30000, 164, 360, 0),
(7232, 55835, 30000, 164, 370, 0),
(7232, 55839, 42000, 164, 420, 0),
(7232, 56234, 150000, 164, 440, 0),
(7232, 56280, 40000, 164, 410, 0),
(7232, 56357, 42000, 164, 420, 0),
(7232, 56400, 150000, 164, 440, 0),
(7232, 56549, 45000, 164, 420, 0),
(7232, 56550, 45000, 164, 420, 0),
(7232, 56551, 45000, 164, 420, 0),
(7232, 56552, 45000, 164, 420, 0),
(7232, 56553, 45000, 164, 420, 0),
(7232, 56554, 45000, 164, 425, 0),
(7232, 56555, 45000, 164, 425, 0),
(7232, 56556, 45000, 164, 425, 0),
(7232, 59405, 30000, 164, 350, 0),
(7232, 59406, 45000, 164, 430, 0),
(7232, 59436, 40000, 164, 395, 0),
(7232, 59438, 40000, 164, 400, 0),
(7232, 59440, 40000, 164, 405, 0),
(7232, 59441, 45000, 164, 415, 0),
(7232, 59442, 40000, 164, 410, 0),
(7232, 61008, 120000, 164, 425, 0),
(7232, 61009, 120000, 164, 420, 0),
(7232, 61010, 120000, 164, 420, 0),
(7232, 63182, 150000, 164, 440, 0),
(7232, 76178, 15000, 164, 425, 0),
(7232, 76179, 40000, 164, 440, 0),
(7232, 76180, 50000, 164, 450, 0),
(7232, 76181, 55000, 164, 460, 0),
(7232, 76182, 60000, 164, 470, 0),
(7232, 76258, 65000, 164, 480, 0),
(7232, 76259, 65000, 164, 490, 0),
(7232, 76260, 65000, 164, 490, 0),
(7232, 76261, 75000, 164, 500, 0),
(7232, 76262, 40000, 164, 440, 0),
(7232, 76263, 50000, 164, 450, 0),
(7232, 76264, 55000, 164, 460, 0),
(7232, 76265, 60000, 164, 470, 0),
(7232, 76266, 65000, 164, 480, 0),
(7232, 76267, 65000, 164, 490, 0),
(7232, 76269, 75000, 164, 500, 0),
(7232, 76270, 75000, 164, 500, 0),
(7232, 76280, 40000, 164, 440, 0),
(7232, 76281, 50000, 164, 450, 0),
(7232, 76283, 55000, 164, 460, 0),
(7232, 76285, 60000, 164, 470, 0),
(7232, 76286, 65000, 164, 480, 0),
(7232, 76287, 65000, 164, 480, 0),
(7232, 76288, 65000, 164, 490, 0),
(7232, 76289, 75000, 164, 500, 0),
(7232, 76291, 50000, 164, 450, 0),
(7232, 76293, 60000, 164, 470, 0),
(7232, 76433, 50000, 164, 460, 0),
(7232, 76434, 60000, 164, 470, 0),
(7232, 76435, 65000, 164, 480, 0),
(7232, 76436, 65000, 164, 480, 0),
(7232, 76437, 65000, 164, 480, 0),
(7232, 76438, 60000, 164, 475, 0),
(7232, 76441, 65000, 164, 490, 0),
(7232, 76474, 60000, 164, 470, 0),
(7232, 76667, 500000, 164, 425, 75);
