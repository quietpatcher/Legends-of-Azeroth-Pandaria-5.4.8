# BotLife

BotLife gives the random bots of a Mists of Pandaria server (5.4.8, build 18414) a daily life. They trade at the auction house,
practise professions, run guilds, visit towns and chat. You can also let them quest, form parties and run dungeons.

This repository is a complete server: the core and playerbots of
[LoA-Pandaria-Playerbots](https://github.com/1LineAtaTime/LoA-Pandaria-Playerbots) by 1LineAtaTime, with BotLife added. The
playerbots module does the fighting, the resting and most of the gear. BotLife decides what a bot that is on its own does with its
time.

> **Beta.** Make a backup of your databases before you try it. Quests, dungeons and raids have not been tested by a human player yet.

## What it does

There are two modules: `modules/mod_botlife` (the bots) and `modules/mod_botlife_report` (bug reports from inside the game). Both
are built and loaded by default, but neither needs the other. To leave one out, delete its folder before you run CMake: CMake
builds every module it finds in `modules` and writes `modules/ModulesLoader.cpp` to match. You then do not need its SQL files either.

| Part | Key | Default |
|---|---|---|
| Auction house: bots post what they do not need and buy upgrades, at a price limit based on the vendor price | `BotLife.AuctionHouse` | on |
| Gathering and crafting professions, fishing, archaeology | `BotLife.Professions`, `Fishing`, `Archaeology` | on |
| Bot guilds with a guild bank, a banker and guild repairs | `BotLife.Guilds`, `GuildBank`, `GuildBankers` | on |
| Town visits: repair, vendor, gear for empty slots | `BotLife.TownVisits`, `VendorGear` | on |
| Flight paths | `BotLife.Taxi` | on |
| Boats and zeppelins | `BotLife.Ferry` | off |
| Guild and zone chat, emotes, guild calendar events | `BotLife.Chat`, `ZoneChat`, `Emotes`, `GuildEvents` | on |
| Quests, for the bots in one level band | `BotLife.Quests`, `QuestMinLevel`, `QuestMaxLevel` | off |
| Quest parties of two to five bots | `BotLife.Parties` | off |
| Dungeon groups of five bots | `BotLife.Dungeons`, `HeroicDungeons` | off |
| Dungeon finder: bots fill the missing roles for a player | `BotLife.LfgFill`, `LfgLead` | off |

All keys, with a short explanation, are in `modules/mod_botlife/conf/botlife.conf.dist`.

With `BotLife.AuctionHouse` on, BotLife also looks after the stock of the auction house bot: mounts it listed far below their
usual price expire, and caged battle pets are added up to `BotLife.AuctionBattlePets`.

A bot guild is a guild that a bot founded. A bot that a player invites to another guild puts spare materials in the first bank
tab, but gives no gold, unless you list the id of that guild in `BotLife.ExtraBotGuilds` or `BotLife.ExtraBotGuildBank`. The second
one also gives the guild bankers and **overwrites** the names and rights of its ranks and the names of its bank tabs.

Bots keep their belongings: `AiPlayerbot.KeepRandomBotItems` (`playerbots.conf`, on by default here) stops the
periodic randomizing of level, gear, bags and gold. Set it to 0 for the behaviour of the playerbots module without BotLife.

## Installation

1. Build this repository from source and set up the game data, the databases and the configuration as described in the
   [setup guide of the core](https://github.com/1LineAtaTime/LoA-Pandaria-Playerbots/blob/982a75d952868eb4bfec4538344d5d1f1e3ef9ab/README.md). Its ready-made downloads do not contain BotLife. The modules are found by CMake; there is
   nothing to switch on.
2. Load the SQL files **before the first start**. The server stops on a query to a table that is missing.

   | File | Database |
   |---|---|
   | `modules/mod_botlife/sql/botlife_quest_playerbots.sql` | playerbots |
   | `modules/mod_botlife/sql/botlife_dungeon_playerbots.sql` | playerbots |
   | `modules/mod_botlife/sql/botlife_guild_playerbots.sql` | playerbots |
   | `modules/mod_botlife/sql/botlife_quest_world.sql` | world |
   | `modules/mod_botlife_report/sql/botlife_report_characters.sql` | characters |
   | `modules/mod_botlife_report/sql/botlife_report_auth.sql` | auth |

   Before you load `botlife_report_auth.sql`, check that the ids 1900 and 1901 in `rbac_permissions` are free, or already belong to
   these commands (`Command: issue` and `Command: bugreport`): the file overwrites their names. If something else uses them, stop
   and choose other ids, in the file and in `mod_botlife_report.cpp`. The files can be run again; the records of the bots and the
   reports are kept.
3. Copy the keys you want to change from `modules/mod_botlife/conf/botlife.conf.dist` to `worldserver.conf`.
   `BotLife.Enable = 0` switches the module off.
4. Optional: `contrib/mmaps/offmesh.txt` has the jumps the bots need in Wailing Caverns. Pass it to `mmaps_generator`
   with `--offMeshInput` when you generate the movement maps of map 43.

Game master commands: `.botlife guilds`, `.botlife taxi status`, `.botlife taxi nodes <bot>`,
`.botlife taxi go <bot> <x> <y> <z>`, `.botlife ferry status` and `.botlife ferry go <bot> <map>`. They need the permission of `.pmon` (1345).

## Bug reports from inside the game

Players install the addon by copying `modules/mod_botlife_report/addon/BotLifeReport` to `Interface/AddOns`. It adds a small
button; `/bug` opens the same window. A report goes through the game to the server and is stored in the table `todo_reports` of
the characters database. Nothing is sent anywhere else, and neither the addon nor the module contains an address.

A report holds the account id, the character name, a category, the text and, if chosen, a quest. The location, the phase and the
selected creature are stored only when the player ticks "send my location", which is off by default. The box is
cleared after every report. The name of a selected player or pet is not stored. What a player types is stored as it is, including
any names in it.

Game masters have `.issue list`, `.issue show <number>` and `.issue add <quest or 0>^<text>`. A report made with `.issue add` always
stores the location of the game master.

Players see their own open points in the addon, and can answer a question about them. That list is read from `todo_issues` and
`todo_notes`, which you fill yourself, by hand or with a script of your own: without that, reports are stored but the list in the
addon stays empty. If you show the texts on a website, escape them, because they are typed in by players.

## What has been tested, and how

+ Automated runs on a test server, with the version this one was prepared from: the bags, the gold and the
  levels of the bots were compared before and after, and scripted clients queued for dungeons with bots.
+ The owner has looked at BotLife on their own server, and the report addon works there.
+ Quests, dungeons and raids have **not** been tested by a human player yet.

## What is missing

+ Battlegrounds and raids: the bots only do there what the playerbots module does.
+ Not every quest can be done by the bots. Quests they keep failing are recorded in `botlife_quest_record` and left alone.
+ Not every dungeon can be finished by a group of bots. A dungeon they fail is left alone for a while, and
  `BotLife.DungeonExcludeMaps` lists the maps they never pick.
+ In the dungeon finder a group is not always filled quickly: it can take a while before the bots have taken all roles.

## Changes outside the modules

BotLife also changes a few files of the core and of `mod_playerbots`: hooks that keep a busy bot where it is and a bot group
together, `KeepRandomBotItems`, bots that stay out of lava in dungeons, a check for doors held by an encounter, and a few
functions to set up a guild without an online guild master. A druid without a specialization now has a combat rotation, and a
bot on its own no longer sells to a vendor what the auction house takes (uncommon items are still sold when its bags are more
than 80% full). `mmaps_generator` can read one-way jumps, and marks all off-mesh connections as ground, so that bots that avoid
lava can use them.

## Problems and questions

Please open an [issue](https://github.com/quietpatcher/Legends-of-Azeroth-Pandaria-5.4.8/issues). Say which quest, creature or dungeon it is about and what you
expected to happen.

## Credits and license

+ 1LineAtaTime and contributors, for LoA-Pandaria-Playerbots, which this module is built on.
+ The authors of the Legends of Azeroth Pandaria Project; see [THANKS](THANKS.md).
+ The AzerothCore mod-playerbots project, where the playerbots module comes from.

BotLife is free software under the GNU General Public License, version 2 or (at your option) any later version. See [COPYING](COPYING.md).
