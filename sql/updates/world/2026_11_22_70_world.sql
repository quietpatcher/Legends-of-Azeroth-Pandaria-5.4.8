-- Golden Lotus dailies (to-do 243): 31 daily quests get the quest giver and turn-in NPC that Wowhead names.
-- What a player sees today: in Mistfall Village (Whitepetal Lake hub) and at the Golden Pagoda these daily quests cannot be
--   picked up at all (no creature_queststarter row) and most cannot be handed in (no creature_questender row); only 6 of them
--   already had the correct ender row (30190, 30194, 30236, 30239, 30263, 30296).
-- Cause: the relation rows were never imported; the Cataclysm Preservation and SkyFire references carry none for these quests either.
-- Source: Wowhead MoP Classic quest pages (wowhead.com/mop-classic/quest=<id>, Quick Facts Start/End link to the npc id, all
--   'Added in patch 5.5.0' = original MoP content), read 22-11-2026. Each row below names its Wowhead npc id. Only quests whose
--   Wowhead start AND end npc id is exactly one of these spawned quest givers (npcflag has 2, one spawn each on map 870) are included:
--   58818 Cook Tope, 58819 Mayor Shiyo, 58820 Merchant Benny, 58911 Rook Stonetoe, 59337 Sun Tenderheart, 59338 Che Wildwalker
--   (all Mistfall Village, area 6031), 58919 Anji Autumnlight, 58920 Kun Autumnlight (Golden Pagoda, area 6035).
--   All 31 quests exist in quest_template with VerifiedBuild 18414.
-- Not included: quests whose Wowhead npc id has no spawn here (58408, 58465, 58468, 58469, 58470, 58471, 58503, 58504, 59332,
--   59333, 59334, 59336, 59341, 59342, 59343, 63266), quests without a Wowhead start npc, 32648 (Empty Crate, patch 5.5.3).
-- Rollback (removes exactly the rows this update added; the 6 ender rows that existed before stay):
--   DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((58819,30190),(58819,30191),(58819,30192),(58818,30193),(59338,30194),(58820,30195),(58818,30196),(58818,30231),(59338,30232),(59338,30235),(59338,30236),(59338,30237),(59338,30238),(59338,30239),(58920,30244),(58920,30245),(58919,30246),(58920,30248),(58920,30249),(58919,30251),(59338,30263),(58919,30264),(59337,30285),(59337,30286),(58911,30287),(58911,30289),(58911,30290),(58911,30296),(58911,30297),(58919,30444),(58911,31293));
--   DELETE FROM `creature_questender` WHERE (`id`,`quest`) IN ((58819,30191),(58819,30192),(58818,30193),(58820,30195),(58818,30196),(58818,30231),(59338,30232),(59338,30235),(59338,30237),(59338,30238),(58920,30244),(58920,30245),(58919,30246),(58920,30248),(58920,30249),(58919,30251),(58919,30264),(59337,30285),(59337,30286),(58911,30287),(58911,30289),(58911,30290),(58911,30297),(58919,30444),(58911,31293));

DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((58819,30190),(58819,30191),(58819,30192),(58818,30193),(59338,30194),(58820,30195),(58818,30196),(58818,30231),(59338,30232),(59338,30235),(59338,30236),(59338,30237),(59338,30238),(59338,30239),(58920,30244),(58920,30245),(58919,30246),(58920,30248),(58920,30249),(58919,30251),(59338,30263),(58919,30264),(59337,30285),(59337,30286),(58911,30287),(58911,30289),(58911,30290),(58911,30296),(58911,30297),(58919,30444),(58911,31293));
INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES
(58819,30190), -- Mayor Shiyo, Wowhead start npc=58819: Sprite Plight
(58819,30191), -- Mayor Shiyo, Wowhead start npc=58819: Steer Clear of the Beer Here
(58819,30192), -- Mayor Shiyo, Wowhead start npc=58819: My Town, Its on Fire
(58818,30193), -- Cook Tope, Wowhead start npc=58818: Meating Expectations
(59338,30194), -- Che Wildwalker, Wowhead start npc=59338: Encroaching Storm
(58820,30195), -- Merchant Benny, Wowhead start npc=58820: Blooming Blossoms
(58818,30196), -- Cook Tope, Wowhead start npc=58818: Lushroom Rush
(58818,30231), -- Cook Tope, Wowhead start npc=58818: Pomfruit Pickup
(59338,30232), -- Che Wildwalker, Wowhead start npc=59338: Ruffling Some Feathers
(59338,30235), -- Che Wildwalker, Wowhead start npc=59338: Quid Pro Quo
(59338,30236), -- Che Wildwalker, Wowhead start npc=59338: Aetha
(59338,30237), -- Che Wildwalker, Wowhead start npc=59338: The Pandaren Uprising Relived
(59338,30238), -- Che Wildwalker, Wowhead start npc=59338: Return to Rest
(59338,30239), -- Che Wildwalker, Wowhead start npc=59338: Lao-Fe the Slavebinder
(58920,30244), -- Kun Autumnlight, Wowhead start npc=58920: Along the Serpents Spine
(58920,30245), -- Kun Autumnlight, Wowhead start npc=58920: Lost Scouts
(58919,30246), -- Anji Autumnlight, Wowhead start npc=58919: Upon the Ramparts
(58920,30248), -- Kun Autumnlight, Wowhead start npc=58920: The Butcher
(58920,30249), -- Kun Autumnlight, Wowhead start npc=58920: Under the Setting Sun
(58919,30251), -- Anji Autumnlight, Wowhead start npc=58919: Vyraxxis, the Krikthik Swarm-Lord
(59338,30263), -- Che Wildwalker, Wowhead start npc=59338: Clearing in the Forest
(58919,30264), -- Anji Autumnlight, Wowhead start npc=58919: Enemy at the Gates
(59337,30285), -- Sun Tenderheart, Wowhead start npc=59337: Wu Kao Scouting Reports
(59337,30286), -- Sun Tenderheart, Wowhead start npc=59337: Backed Into a Corner
(58911,30287), -- Rook Stonetoe, Wowhead start npc=58911: Mogu Make Poor House Guests
(58911,30289), -- Rook Stonetoe, Wowhead start npc=58911: Freeing Mind and Body
(58911,30290), -- Rook Stonetoe, Wowhead start npc=58911: Stonebound Killers
(58911,30296), -- Rook Stonetoe, Wowhead start npc=58911: Gaohun the Soul-Severer
(58911,30297), -- Rook Stonetoe, Wowhead start npc=58911: Baolai the Immolator
(58919,30444), -- Anji Autumnlight, Wowhead start npc=58919: No Reprieve
(58911,31293); -- Rook Stonetoe, Wowhead start npc=58911: Mogu Make Poor House Guests

DELETE FROM `creature_questender` WHERE (`id`,`quest`) IN ((58819,30190),(58819,30191),(58819,30192),(58818,30193),(59338,30194),(58820,30195),(58818,30196),(58818,30231),(59338,30232),(59338,30235),(59338,30236),(59338,30237),(59338,30238),(59338,30239),(58920,30244),(58920,30245),(58919,30246),(58920,30248),(58920,30249),(58919,30251),(59338,30263),(58919,30264),(59337,30285),(59337,30286),(58911,30287),(58911,30289),(58911,30290),(58911,30296),(58911,30297),(58919,30444),(58911,31293));
INSERT INTO `creature_questender` (`id`,`quest`) VALUES
(58819,30190), -- Mayor Shiyo, Wowhead end npc=58819: Sprite Plight
(58819,30191), -- Mayor Shiyo, Wowhead end npc=58819: Steer Clear of the Beer Here
(58819,30192), -- Mayor Shiyo, Wowhead end npc=58819: My Town, Its on Fire
(58818,30193), -- Cook Tope, Wowhead end npc=58818: Meating Expectations
(59338,30194), -- Che Wildwalker, Wowhead end npc=59338: Encroaching Storm
(58820,30195), -- Merchant Benny, Wowhead end npc=58820: Blooming Blossoms
(58818,30196), -- Cook Tope, Wowhead end npc=58818: Lushroom Rush
(58818,30231), -- Cook Tope, Wowhead end npc=58818: Pomfruit Pickup
(59338,30232), -- Che Wildwalker, Wowhead end npc=59338: Ruffling Some Feathers
(59338,30235), -- Che Wildwalker, Wowhead end npc=59338: Quid Pro Quo
(59338,30236), -- Che Wildwalker, Wowhead end npc=59338: Aetha
(59338,30237), -- Che Wildwalker, Wowhead end npc=59338: The Pandaren Uprising Relived
(59338,30238), -- Che Wildwalker, Wowhead end npc=59338: Return to Rest
(59338,30239), -- Che Wildwalker, Wowhead end npc=59338: Lao-Fe the Slavebinder
(58920,30244), -- Kun Autumnlight, Wowhead end npc=58920: Along the Serpents Spine
(58920,30245), -- Kun Autumnlight, Wowhead end npc=58920: Lost Scouts
(58919,30246), -- Anji Autumnlight, Wowhead end npc=58919: Upon the Ramparts
(58920,30248), -- Kun Autumnlight, Wowhead end npc=58920: The Butcher
(58920,30249), -- Kun Autumnlight, Wowhead end npc=58920: Under the Setting Sun
(58919,30251), -- Anji Autumnlight, Wowhead end npc=58919: Vyraxxis, the Krikthik Swarm-Lord
(59338,30263), -- Che Wildwalker, Wowhead end npc=59338: Clearing in the Forest
(58919,30264), -- Anji Autumnlight, Wowhead end npc=58919: Enemy at the Gates
(59337,30285), -- Sun Tenderheart, Wowhead end npc=59337: Wu Kao Scouting Reports
(59337,30286), -- Sun Tenderheart, Wowhead end npc=59337: Backed Into a Corner
(58911,30287), -- Rook Stonetoe, Wowhead end npc=58911: Mogu Make Poor House Guests
(58911,30289), -- Rook Stonetoe, Wowhead end npc=58911: Freeing Mind and Body
(58911,30290), -- Rook Stonetoe, Wowhead end npc=58911: Stonebound Killers
(58911,30296), -- Rook Stonetoe, Wowhead end npc=58911: Gaohun the Soul-Severer
(58911,30297), -- Rook Stonetoe, Wowhead end npc=58911: Baolai the Immolator
(58919,30444), -- Anji Autumnlight, Wowhead end npc=58919: No Reprieve
(58911,31293); -- Rook Stonetoe, Wowhead end npc=58911: Mogu Make Poor House Guests
