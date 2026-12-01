-- Rollback: rollback_2026_11_30_33_world.sql (PrevQuestID back to 28560 on quests 9327 and 9329).
-- Entities: quests 9327 and 9329 "The Forsaken" (Arcanist Vandril, Ghostlands), quest 28560 "Warchief's Command: Ghostlands!".
-- Cause: both quests required quest 28560 to be rewarded first. 28560 is the optional breadcrumb from the Warchief's
--   Command Board in Silvermoon that sends the player to Arcanist Vandril, so a player who walked to Tranquillien
--   without using the board was never offered "The Forsaken".
-- Source: Cataclysm Preservation Project world database (4.3.4), `quest_template_addon`: PrevQuestID 0 on 9327 and 9329.
--   Wowhead (MoP Classic) quest 28560: starts at the Warchief's Command Board, ends at Arcanist Vandril, and cannot be
--   taken any more once "The Forsaken" is done, which makes it the breadcrumb and not a requirement.
UPDATE `quest_template_addon` SET `PrevQuestID`=0 WHERE `ID` IN (9327,9329) AND `PrevQuestID`=28560;
