-- Rollback: DELETE FROM `creature_text` WHERE `CreatureID` IN (52863,52838,52845,52669,53258,52906,52907,52903,52904); (none of these entries had creature_text before this file)
-- Source: 5.4.8 broadcast_text rows 51482-51495, 51505, 51521-51551, 51769-51779 (text, sound id) and the Cataclysm 4.3.4 sniff broadcast_text (same rows).
-- Speakers: LegionCore 7.3.5 creature_text names Leyara 52863 for 51485, Hamuul 52838 for 51494, Malfurion 52845 for 51495, Elderlimb 52906 for 51523/51532,
-- Thisalee 52907 for 51505/51530, Tholo 52903 for 51521/51531/51547/51549, Anren 52904 for 51542/51545; Wowhead quest 29195 comment quotes Hamuul for 51490;
-- Wowhead quest 29197 comment (Ketho, 4.1) lists the druid greeting/farewell pairs. Voice sets: Leyara 24924-24927, Hamuul 24855-24859, Malfurion 24963-24966,
-- Lord Rhyolith 24550-24551 (same sound ids as raid Lord Rhyolith 52558). 51769 addresses Malfurion and 51771/51773 answer "Matoclaw": 51769 = Matoclaw.
-- Quests 29195 A Ritual of Flame (Leyara, Hamuul, Malfurion), 29197 Caught Unawares (field druids), 29198 The Sanctuary Must Not Fall (Matoclaw, Malfurion, Hamuul, Rhyolith 53258).
-- Texts only: nothing calls these groups until the event scripts for 29195/29197/29198 exist. Group order follows the voice order, not a confirmed timeline.
DELETE FROM `creature_text` WHERE `CreatureID` IN (52863,52838,52845,52669,53258,52906,52907,52903,52904);
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(52863,0,0,'Minions of the Firelord, lay waste to these invaders! The Guardians of Hyjal shall burn for their arrogance!',12,0,100,0,0,24924,0,51482,0,'Leyara - A Ritual of Flame - arrival'),
(52863,1,0,'You will all suffer the wrath of Ragnaros!',12,0,100,0,0,24925,0,51483,0,'Leyara - A Ritual of Flame - combat'),
(52863,2,0,'DIE!!!',12,0,100,0,0,24926,0,51484,0,'Leyara - A Ritual of Flame - combat'),
(52863,3,0,'No matter. I shall watch Hyjal burn from afar.',12,0,100,0,0,24927,0,51485,0,'Leyara - A Ritual of Flame - leaves'),
(52838,0,0,'Druids, hold your fire! She is unarmed!',12,0,100,0,0,24855,0,51490,0,'Arch Druid Hamuul Runetotem - A Ritual of Flame'),
(52838,1,0,'A flame druid... she is dangerous, Malfurion. You know her?',12,0,100,0,0,24856,0,51494,0,'Arch Druid Hamuul Runetotem - A Ritual of Flame'),
(52838,2,0,'Hold them back! We need to buy more time!',12,0,100,0,0,24857,0,51775,0,'Arch Druid Hamuul Runetotem - The Sanctuary Must Not Fall'),
(52838,3,0,'Stand strong!  Only a bit longer!',12,0,100,0,0,24859,0,51779,0,'Arch Druid Hamuul Runetotem - The Sanctuary Must Not Fall'),
(52845,0,0,'Wait a moment... I know that girl. Leyara, is that you?',12,0,100,0,0,24963,0,51491,0,'Malfurion Stormrage - A Ritual of Flame'),
(52845,1,0,'Yes, Hamuul. And she''s more dangerous than you know.',12,0,100,0,0,24964,0,51495,0,'Malfurion Stormrage - A Ritual of Flame'),
(52845,2,0,'No, Matoclaw.  Ragnaros will not be content to send mere foot soldiers to attack us.',12,0,100,0,0,0,0,51771,0,'Malfurion Stormrage - The Sanctuary Must Not Fall'),
(52845,3,0,'I sense something larger is coming, and we will need the strength of Malorne if we are to survive.',12,0,100,0,0,0,0,51772,0,'Malfurion Stormrage - The Sanctuary Must Not Fall'),
(52845,4,0,'Have patience, Matoclaw.  The ritual is nearly complete.',12,0,100,0,0,0,0,51773,0,'Malfurion Stormrage - The Sanctuary Must Not Fall'),
(52845,5,0,'Hold the line!  They must not break through!',12,0,100,0,0,24966,0,51777,0,'Malfurion Stormrage - The Sanctuary Must Not Fall'),
(52669,0,0,'The invaders are fast approaching, Malfurion. Give up this ritual, and join the fight!',12,0,100,0,0,0,0,51769,0,'Matoclaw - The Sanctuary Must Not Fall'),
(53258,0,0,'Buuurrnnnn!',14,0,100,0,0,24550,0,51776,0,'Lord Rhyolith - The Sanctuary Must Not Fall'),
(53258,1,0,'Succumb to living flame!',14,0,100,0,0,24551,0,51778,0,'Lord Rhyolith - The Sanctuary Must Not Fall'),
(52906,0,0,'Your arrival is timely, $r.  I tire of fighting these wretched things.',12,0,100,0,0,0,0,51523,0,'Elderlimb - Caught Unawares - greeting'),
(52906,1,0,'I can hold them off from here, $r. We will meet again at the Sanctuary of Malorne.',12,0,100,0,0,0,0,51532,0,'Elderlimb - Caught Unawares - farewell'),
(52907,0,0,'Hey $n, you''re here!  These guys came out of nowhere!  Help me out while I catch my breath.',12,0,100,0,0,0,0,51505,0,'Thisalee Crow - Caught Unawares - greeting'),
(52907,1,0,'I can handle things from here. I''ll meet you back at the Sanctuary, $n.',12,0,100,0,0,0,0,51530,0,'Thisalee Crow - Caught Unawares - farewell'),
(52903,0,0,'Look, Anren! $n has come to help us!',12,0,100,0,0,0,0,51521,0,'Tholo Whitehoof - Caught Unawares - greeting'),
(52903,1,0,'Thank you, $n. As long as we stay together, Anren and I will be fine. Go check on the others!',12,0,100,0,0,0,0,51531,0,'Tholo Whitehoof - Caught Unawares - farewell'),
(52903,2,0,'I will stay with you, Anren!',12,0,20,0,0,0,0,51547,0,'Tholo Whitehoof - Caught Unawares - random'),
(52903,2,1,'You are a good friend, Anren!',12,0,20,0,0,0,0,51548,0,'Tholo Whitehoof - Caught Unawares - random'),
(52903,2,2,'I will protect you, Anren!',12,0,20,0,0,0,0,51549,0,'Tholo Whitehoof - Caught Unawares - random'),
(52903,2,3,'Together we can do anything, Anren!',12,0,20,0,0,0,0,51550,0,'Tholo Whitehoof - Caught Unawares - random'),
(52903,2,4,'I am here, Anren!',12,0,20,0,0,0,0,51551,0,'Tholo Whitehoof - Caught Unawares - random'),
(52904,0,0,'I am with you, Tholo!',12,0,20,0,0,0,0,51542,0,'Anren Shadowseeker - Caught Unawares - random'),
(52904,0,1,'Stay on my back, Tholo!',12,0,20,0,0,0,0,51543,0,'Anren Shadowseeker - Caught Unawares - random'),
(52904,0,2,'We must stay together, Tholo!',12,0,20,0,0,0,0,51544,0,'Anren Shadowseeker - Caught Unawares - random'),
(52904,0,3,'You are a good friend, Tholo!',12,0,20,0,0,0,0,51545,0,'Anren Shadowseeker - Caught Unawares - random'),
(52904,0,4,'I have your back, Tholo!',12,0,20,0,0,0,0,51546,0,'Anren Shadowseeker - Caught Unawares - random');
