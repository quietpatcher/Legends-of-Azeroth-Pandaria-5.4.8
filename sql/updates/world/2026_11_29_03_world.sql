-- Rollback:
--   UPDATE `quest_template_addon` SET `ExclusiveGroup`=0 WHERE `ID` IN (25122,25123);
-- Source: Wowhead Cataclysm quest series for 25125 Light at the End of the Tunnel: step 1 is Morale Boost (25122) together with Throw It On the Ground!
--   (25123), step 2 is 25125. Legion 7.3.5 world database, quest_template_addon: 25122 and 25123 both ExclusiveGroup -25122, NextQuestID 25125.
--   A negative group means every quest of the group must be rewarded before the NextQuestID quest is offered; ours has 0, so 25125 was offered
--   after 25122 alone. 25124 (Brute Brutality) has no quest giver in any source and stays untouched.
UPDATE `quest_template_addon` SET `ExclusiveGroup`=-25122 WHERE `ID` IN (25122,25123);
