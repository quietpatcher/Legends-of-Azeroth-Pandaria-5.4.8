-- Gyrocopters 32235 Flash! Aaaaaahhhh! is hidden at Blood Guard Gro'tash (67880) because dev has PrevQuestID 32128 (Another One Bites the Dust) on it; chain direction was inverted. Prev removed; the reverse link 32128.NextQuestID=32235 removed too. RewardNextQuest 32235 -> 32128 (already in quest_template) stays: turning in Flash auto-offers Another One Bites the Dust.
-- Source: SkyFire ref (32235 PrevQuestId 0, NextQuestIdChain 32128), LegionCore 7.3.5 dump (32235 PrevQuestID 0, NextQuestID 32128, RewardNextQuest 32128; 32128 Prev only the deprecated 32125), Wowhead mop-classic series "1. Flash! Aaaaaahhhh!" then Another One Bites the Dust, both start/end Gro'tash. Only ref_alex has Prev 32128 on 32235 (origin of the dev state).
-- Evidence level: HIGH for Prev removal (SkyFire + Legion + Wowhead agree), MEDIUM for leaving 32128 directly offerable (Legion makes it follow Flash; strict variant in note, not applied).
-- Rollback: rollback_flash_chain.sql

UPDATE quest_template_addon SET PrevQuestID = 0 WHERE ID = 32235 AND PrevQuestID = 32128;
UPDATE quest_template_addon SET NextQuestID = 0 WHERE ID = 32128 AND NextQuestID = 32235;
