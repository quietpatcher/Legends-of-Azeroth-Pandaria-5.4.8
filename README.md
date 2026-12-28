# BotLife

BotLife gives the random bots of a Mists of Pandaria server (5.4.8, build 18414) a daily life. They trade at the auction house,
practise professions, run guilds, visit towns and chat. You can also let them quest, form parties and run dungeons.

This repository is a complete server: the core and playerbots of
[LoA-Pandaria-Playerbots](https://github.com/1LineAtaTime/LoA-Pandaria-Playerbots) by 1LineAtaTime, with BotLife added. The
playerbots module does the fighting, the resting and most of the gear. BotLife decides what a bot that is on its own does with its
time.

> **Beta.** Make a backup of your databases before you try it. Quests, dungeons and raids have hardly been tested by
> human players yet. See [what has been tested](#what-has-been-tested-and-how) and [what we are working on now](#what-we-are-working-on-now).

## What is new in v0.2.0-beta

+ **Dungeons.** Groups of bots get further in Blackfathom Deeps, Gnomeregan, Uldaman, Dire Maul (Warpwood Quarter), Shado-Pan
  Monastery and Gate of the Setting Sun: they use the altars, levers and NPCs that open the way to the next boss, stay off ground
  that is being shelled, and go to the bosses before far trash.
+ **Dungeon finder.** Bots that cannot leave their starting zone yet are no longer picked to fill a group.
+ **Orders to bots.** Repairs for `stay`, `move from group`, `pull`, `co`, `nc`, `flee`, `max dps` and `stats`. A bot that is busy with
  its own life also answers when you whisper to it or invite it, and a goblin or worgen bot you call can leave its starting zone.
  Called bots follow a player through the portal of a dungeon, and come back to the dungeon after a wipe.
+ **Battlegrounds.** Players are sent out two minutes after the end. Before, nobody was sent out.
+ **Repairs.** A write to the database that fails because of a deadlock is repeated, and a small memory leak in the travel code of bots
  is repaired. These two were not tested on their own.
+ **Heroic dungeons.** With `BotLife.HeroicDungeons = 0`, the default, groups of five bots picked heroic dungeons anyway.
  That is repaired. The repair was not tested on its own.
+ **Server stop repaired.** A hunter of an addclass account that was called by name from another map got its pet on the map it had
  left, and the server then stopped when that bot logged out, died or was teleported to another map. Before the repair the server
  stopped in all three tests, after it in none.
+ **Messages to the player.** A bot that refuses an order says why, at most once per ten seconds.
+ **Guild recruiters**, a new optional module, off by default: `modules/mod_guild_recruiter`.
+ **Auction house buyer.** `AuctionHouseBot.Buyer.Baseprice.*` is 1 now in `worldserver.conf.dist`. If you already have a
  `worldserver.conf`, change these seven keys yourself, see [Upgrading](#upgrading-from-v010-beta).
+ **Example module removed.** `modules/mod_exemple` told every player at login that the server runs the "exemple announce module".

## What it does

There are three modules: `modules/mod_botlife` (the bots), `modules/mod_botlife_report` (bug reports from inside the game) and
`modules/mod_guild_recruiter` (NPCs that help new players find a guild). All are built and loaded by default, but none needs the
others. To leave one out, delete its folder before you run CMake: CMake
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
| Quests, for the bots in one level band (levels 1 to 10 by default, higher is experimental) | `BotLife.Quests`, `QuestMinLevel`, `QuestMaxLevel` | off |
| Quest parties of two to five bots | `BotLife.Parties` | off |
| Dungeon groups of five bots | `BotLife.Dungeons`, `HeroicDungeons` | off |
| Dungeon finder: bots fill the missing roles for a player | `BotLife.LfgFill`, `LfgLead` | off |
| Guild recruiters for new players | `GuildRecruiter.Enable` | off |

All keys of BotLife, with a short explanation, are in `modules/mod_botlife/conf/botlife.conf.dist`; the key of the guild recruiters
is in `modules/mod_guild_recruiter/conf/guild_recruiter.conf.dist`.

With `BotLife.AuctionHouse` on, BotLife also looks after the stock of the auction house bot: mounts it listed far below their
usual price expire, and caged battle pets are added up to `BotLife.AuctionBattlePets`.

A bot guild is a guild that a bot founded. A bot that a player invites to another guild puts spare materials in the first bank
tab, but gives no gold, unless you list the id of that guild in `BotLife.ExtraBotGuilds` or `BotLife.ExtraBotGuildBank`. The second
one also gives the guild bankers and **overwrites** the names and rights of its ranks and the names of its bank tabs.

Bots are not randomized again: `AiPlayerbot.KeepRandomBotItems` (`playerbots.conf`, on by default here) stops the
periodic randomizing of level, gear, bags and gold. Set it to 0 for the behaviour of the playerbots module without BotLife.

Gaining a level still changes the gear of a random bot, also with that key on: where the server has a clearly better piece for a
slot, the bot gets it and the piece it wore is destroyed. Set `AiPlayerbot.AutoUpgradeEquip = 0` (on by default) if bots must keep what
they wear; they then have to find or buy their own upgrades. Bots often do not put on the gear they buy.

Bots do still lose items, and sometimes many: before a visit to town they destroy trade goods without a sell price, such as enchanting
dust and essences, and they do not collect mails with unsold auctions, so those items are gone after 30 days. In town they also sell to
vendors and at the auction house. See [what has been tested](#what-has-been-tested-and-how) for what we measured.

## Who works on this now

| | |
|---|---|
| [quietpatcher](https://github.com/quietpatcher) | BotLife, and fixes for the core |
| [1LineAtaTime](https://github.com/1LineAtaTime) | Maintainer of [LoA-Pandaria-Playerbots](https://github.com/1LineAtaTime/LoA-Pandaria-Playerbots), the core and playerbots that BotLife is built on |
| [oiuv](https://github.com/oiuv), [alex-r-bi](https://github.com/alex-r-bi), [Brass-Ebort](https://github.com/Brass-Ebort), [leelf00](https://github.com/leelf00), [DeltaTho](https://github.com/DeltaTho) | Contributors to LoA-Pandaria-Playerbots since October 2026 |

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

## Upgrading from v0.1.0-beta

1. Stop the world server and make a backup of your databases.
2. Run CMake again and build this version; the list of modules has changed. BotLife and the bug reports have the **same tables** as in v0.1.0-beta: there is no SQL file you must load.
   Running the six files above again does no harm.
3. In your own `worldserver.conf`, set these seven keys to 1. The new `worldserver.conf.dist` does not change a file you already have,
   and a key that is missing counts as the old value:

   ```
   AuctionHouseBot.Buyer.Baseprice.Gray = 1
   AuctionHouseBot.Buyer.Baseprice.White = 1
   AuctionHouseBot.Buyer.Baseprice.Green = 1
   AuctionHouseBot.Buyer.Baseprice.Blue = 1
   AuctionHouseBot.Buyer.Baseprice.Purple = 1
   AuctionHouseBot.Buyer.Baseprice.Orange = 1
   AuctionHouseBot.Buyer.Baseprice.Yellow = 1
   ```

   This matters when the buyer of the auction house bot is on. With the old values it pays 35 to 54 silver and more for goods that a
   vendor sells for a few copper, and players can make unlimited gold with that.
4. Only if you want the guild recruiters: follow the next section.

## Guild recruiters (optional)

Recruiters of both factions stand where the starting zones end. They ask a new player up to three questions, name at most
three guilds, and add the player to the one that is chosen and confirmed. They also have a short quest. Bots do not get it.
Anyone who joins through a recruiter can do so once in 24 hours per character and twice per account, because the daily limits of
the guild bank start again for every new member.

No guild is on offer until you add one. With the world server off, load these files in this order; both can be run again, and the
guilds you added stay:

| | File | Database |
|---|---|---|
| 1 | `modules/mod_guild_recruiter/sql/guild_recruiter_characters.sql` | characters |
| 2 | `modules/mod_guild_recruiter/sql/guild_recruiter_world.sql` | world |

Before you load the second file, check that nothing else on your server uses its ids, because the file **replaces** them:
`creature_template` 990014 and 990015, `quest_template` 99104 and 99105, `npc_text` 9900101 to 9900117 and `broadcast_text`
2000990101 to 2000990117. Everything that belongs to these creatures and quests is replaced too: their spawns, models, texts,
translations, conditions, objectives and the links between them.

Then add your guilds to the table `guild_recruiter_guild` (there is an example in the first file), set `GuildRecruiter.Enable = 1` in
`worldserver.conf` and start the server. After a change in the tables, `.reload config` reads them again. A row holds the id and the creation date of the guild; when
they do not match the guild with that id, the row is ignored and `DBErrors.log` says so. A row of a guild that no longer exists also blocks its
id: before you add a new guild that got the same id, delete the old row. The files in
`modules/mod_guild_recruiter/sql/undo` remove what the two files added. They do not bring back what stood under these ids before:
for that you need your backup.

## Versions

| Part | Tested with v0.1.0-beta | Tested with v0.2.0-beta |
|---|---|---|
| Game client | 5.4.8, build 18414 | 5.4.8, build 18414, with the report addon |
| Core and playerbots | LoA-Pandaria-Playerbots, commit `982a75d95` | the same commit |
| Operating system | Ubuntu 24.04 | Ubuntu 24.04 |
| Compiler | GCC 13.3, CMake 3.28, Boost 1.83 | the same versions |
| Database | MySQL 8.0.46 from Ubuntu | the same version |

Other systems and versions may work, but we have not tried them. **MySQL 9.7 LTS** is being tried on a test server: moving a small
sample database from 8.0 through 8.4 to 9.7 went well, and two development versions newer than v0.2.0-beta each ran on it for 131 minutes
without a crash. v0.2.0-beta itself has not run on it. Do not use it for a real server. One
difference we know: `MD5()` and `SHA1()` are no longer built in, they need the component `component_classic_hashing`.

Keep MySQL up to date. The security fixes of November 2026 (such as CVE-2026-127428) are in the Ubuntu 24.04 package
8.0.46-0ubuntu0.24.04.6, and in 8.4.13.1 and 9.7.4.1 from Oracle. Let MySQL listen on 127.0.0.1 only when the world server runs on
the same machine.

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

Players see their own points in the addon, and can answer a question about them. That list is read from `todo_issues`, which you fill
yourself, by hand or with a script of your own: a report does not become a point by itself. A player only sees a point when `account` is
the id of the account that reported it, or `ask_account` the id of the account that has to answer a question; put the question itself in
`question`. Without those columns the list in the addon stays empty. Answers are stored in `todo_replies`. The notes in `todo_notes` are
only for game masters, with `.issue show`. If you show the texts on a website, escape them, because they are typed in by players.

## What has been tested, and how

"Development version" below is the version of our own that v0.2.0-beta was made from. Its BotLife code is
the same apart from table names, comments, test code of our own, the repairs for orders to bots, a repair that repeats a database
write after a deadlock, and the repair of `BotLife.HeroicDungeons = 0`. Those repairs were made later, in a newer development version. Some other changes of ours are not in this repository. Two repairs that
help called bots to follow a player into a dungeon and to come back there after they died are in this
repository. They were tested in a development version, in Ragefire Chasm with four called bots: all four
followed through the portal, and all four came back after a wipe.

v0.2.0-beta itself. The build, the empty start and the upgrade were done on 28 December 2026 with exactly this code; only this
README changed after that:

+ Clean build from this repository on Ubuntu 24.04: the world server, the login server and `mmaps_generator` were built without errors.
+ Start with new, empty databases, by the steps under [Installation](#installation): 16 of 17 checks were good and none
  failed. After 15 minutes 500 bots were online, 481 of them had moved more than 20 yards and they had handed in 1,260 quests; the server
  then stopped cleanly. The check that needs a look is `DBErrors.log`, with 51 lines about the world database and none about BotLife.
+ Upgrade of the databases of v0.1.0-beta, by the steps under [Upgrading](#upgrading-from-v010-beta): 65 of 70 checks
  were good, 5 need a look and none failed. These were test databases with 1,056 characters after 15 minutes of play, and we compared them
  before and after two starts of 15 and 5 minutes. No character, level, finished quest or guild was lost. The 5 are: other lines in
  `DBErrors.log`, none about BotLife; the name or the rights of guild ranks, 6 of 110 after the first start and 3 of 115 after the second;
  and items: after the first start 76 of 724 bots had less than half of their old items left, 5 of them none, and after the second start 8 of
  730 had less than half left. No bot was left without gear.
+ The report addon in the game, just before the last repairs of this version: one session with the real 5.4.8 client. The *Bug* button
  opened the window with the mouse. A report sent with the mouse and an answer to a question about it, sent with Enter, were both in the
  database, and the addon gave no Lua errors. The report shows up in the list of the player after the maintainer has taken it over; in
  this test we did that by hand in the database. Logging out at the end of the session was not seen, so that part is not tested.
+ Longer runs: not tested. The longest run of this version itself was 15 minutes; see below for the development versions.
+ The guild recruiters, as a module of their own: with one example guild the server loaded the module and the 14 recruiters, and there was
  no line about them in `DBErrors.log`. Talking to them and joining a guild through them was not tested in this form.
+ Windows: not tested. We only build and run BotLife on Linux.

The development version of v0.2.0-beta, in automated runs on a test server:

+ Dungeons: in 131 minutes groups of five bots killed the last boss in 47 of 50 runs in six dungeons: Blackfathom Deeps, Gnomeregan,
  Uldaman, Dire Maul (Warpwood Quarter), Shado-Pan Monastery and Gate of the Setting Sun. Every boss was certainly dead
  in 33 of the 50 runs. In all 8 Gnomeregan runs Grubbis was missing, because the bots never start the event that brings him out; in 5 of
  the 6 Uldaman runs the boss Ironaya was skipped; 3 of the 16 runs in Gate of the Setting Sun were not finished; and in one run in
  Blackfathom Deeps the log does not show whether Lorgus Jett died.
  Between this test and v0.2.0-beta four things changed in the dungeon code: test code was removed, the time limits of a group stand
  still while the player keeps its leader waiting, a database write is repeated after a deadlock, and groups of bots no longer pick heroic
  dungeons when `BotLife.HeroicDungeons` is 0.
+ Dungeon finder: in three rounds in a row all 9 groups were complete and inside within 60 seconds.
  In the second round one group needed a second proposal, because the first one failed. In every round the scripted player played one
  dungeon on. It was finished in 2 of the 3 rounds, in 9 and 6 minutes and without deaths; in the first round all four bosses died, but
  the finder never reported the end, the player died twice and was revived once with a game master command.
  In the last round 2 of the 36 bots had lost 60% and 70% of their stacks of items, and one of them 74% of its gold.
+ A scripted player with four bots it had called finished a dungeon, with all four bosses, in 8 minutes.
+ Warsong Gulch with bots was played to the end, but the scripted player had to be revived five times with a game master command.
  Shortly after the match all 19 bots had left the battleground, but only 10 of them stood within 300 yards of the place they had joined
  from. In a newer version, measured ten minutes after the match, that was 9 of 19.
  Afterwards 5 of the 19 bots had lost more than half of their stacks of items, and four of them 22 to 60% of their gold.
+ Our investigation of six of the bots that lost items points to visits to town: they sold items and spent the gold on crafting
  materials, auctions and gear, some of which they never wore. Bags were not emptied. For two bots part of the gold is not explained,
  because the log does not show every purchase.
+ Orders to bots: eight orders failed. They were repaired after that, see [what we are working on now](#what-we-are-working-on-now).
+ Auction house buyer: with the old `Baseprice` values it bought 280 of 280 auctions of vendor goods; with 1 it bought none of them, and
  still 200 of 200 normal auctions.
+ The guild recruiters: the talk, the refusals, the quests and joining were tested with scripted clients, before they became a module of
  their own.

Other development versions:

+ 24 hours without a crash or a restart, on a realm with 600 bots, with a version from the day v0.1.0-beta came
  out, without the changes of v0.2.0-beta. The world server used 10.5 GB of memory after 16.5 hours and 11.5 GB after 24 hours, and it was
  still growing.
+ Quests up to level 90, with a version newer than v0.2.0-beta: two rounds of two hours with the same 534 bots, one with
  `BotLife.QuestMaxLevel` at 10 and one at 90. Above the limit the playerbots module does the quests. With 90 the bots above level 10
  finished many more quests, but they also died much more often:

  | Level of the bot at the start | Quests handed in per bot per hour, limit 10 / 90 | Deaths per bot per hour, limit 10 / 90 |
  |---|---|---|
  | 11 to 59 | 0.10 / 3.67 | 0.29 / 0.97 |
  | 60 to 84 | 0.08 / 2.65 | 0.19 / 1.40 |
  | 85 to 89 | 0.10 / 2.21 | 0.71 / 4.60 |
  | 90 | 0.02 / 4.32 | 0.18 / 1.09 |

  Most bots of level 85 to 89 were raised from level 80 to 84 for this test and had the gear of their old level.

v0.1.0-beta:

+ Automated runs on a test server, with the version it was prepared from: the bags, the gold and the
  levels of the bots were compared before and after, and scripted clients queued for dungeons with bots.
+ The price limit for auctions was tested in a development version from before v0.1.0-beta: in 75 minutes the bots bought 394 of 2,553
  auctions priced at the limit, and none of 2,554 priced at five times the limit. The extra limit for items that a vendor also sells
  was not tested then. It was tested with v0.2.0-beta, just before its last repairs: in 66 minutes the bots bought 313 auctions priced at the
  vendor price, and none that were priced above it.
+ A first user reported that bots do too little damage on large groups of enemies in tier 14 and do not know the boss fights. We are still
  measuring the damage. Our first two runs on 28 December did not give figures we can use for most specializations. Repairs will be
  in a later version.

The owner has looked at BotLife on their own server, and the report addon works there; both were versions from before v0.2.0-beta. Apart
from that and the report above, quests, dungeons and raids have **not** been tested by human players.

## What we are working on now

Last updated: 28 December 2026.

+ **v0.2.0-beta** is this version. What is new is [at the top](#what-is-new-in-v020-beta).
+ **Orders to bots.** Eight orders failed in our test of the development version: `stay`, `move from group`, `pull`, `co`, `nc`, `flee`,
  `max dps` and `stats`. The repairs are in v0.2.0-beta. In a newer development version with these repairs 55 of 56 checks of calling
  bots, giving them orders and finishing a dungeon with them were good; `move from group` failed. After its repair all 56 checks were
  good, in two runs with two development versions. Those versions also had the two repairs for called bots in dungeons.
+ **Damage on large pulls**, reported for v0.1.0-beta. We are measuring the damage of each specialization against one and against
  fifteen enemies. There are no usable figures yet for most of them. Repairs will be in a later version, not in v0.2.0-beta.
+ **Memory.** The world server keeps growing: 10.5 GB after 16.5 hours and 11.5 GB after 24 hours with 600 bots, measured in a development
  version from before v0.2.0-beta. In a test of eight hours, also with a
  development version from before v0.2.0-beta, the memory in use grew by 240 MB per hour at first and by 55 MB per hour in the last hours.
  The largest leak we found: the memory of a bot is not released when it logs out. That is repaired in a newer development version, but
  **not in v0.2.0-beta**, because we have not measured the repair over hours yet. A restart gives the memory back.
+ **Long uptime.** After 49.7 days without a restart the timers of BotLife stop working and bots stand still. Restart the server before
  that. The repair is in a newer development version.
+ **Quests above level 10.** Experimental. Bots finish many more quests in our test of a newer version, but they also die much more often,
  so the default of `BotLife.QuestMaxLevel` stays at 10. The deaths come first.
+ **MySQL 9.7**, see [Versions](#versions).
+ **Later:** heroic dungeons, then raids.

## What is missing

+ Battlegrounds and raids: the bots only do there what the playerbots module does.
+ Not every quest can be done by the bots. Quests they keep failing are recorded in `botlife_quest_record` and left alone.
+ Not every dungeon can be finished by a group of bots. A dungeon they fail is left alone for a while, and
  `BotLife.DungeonExcludeMaps` lists the maps they never pick.
+ Bots do not start the event of Blastmaster Emi Shortfuse in Gnomeregan, so a group of bots does not meet the boss Grubbis there. In
  Uldaman they usually skip the boss Ironaya.
+ In the dungeon finder a group is not always filled quickly: it can take a while before the bots have taken all roles.

## Changes outside the modules

BotLife also changes a few files of the core and of `mod_playerbots`: hooks that keep a busy bot where it is and a bot group
together, `KeepRandomBotItems`, bots that stay out of lava in dungeons, a check for doors held by an encounter, and a few
functions to set up a guild without an online guild master. A druid without a specialization now has a combat rotation, and a
bot on its own no longer sells to a vendor what the auction house takes (uncommon items are still sold when its bags are more
than 80% full). `mmaps_generator` can read one-way jumps, and marks all off-mesh connections as ground, so that bots that avoid
lava can use them. Players are sent out of a battleground two minutes after the end, and a pet that is no longer the current pet
of its owner is removed instead of stopping the server.

## Problems and questions

Please open an [issue](https://github.com/quietpatcher/Legends-of-Azeroth-Pandaria-5.4.8/issues). Say which quest, creature or dungeon it is about and what you
expected to happen.

## Credits and license

+ The people who work on this now are [at the top of this page](#who-works-on-this-now).
+ The authors of the Legends of Azeroth Pandaria Project and the older projects it comes from are in the
  [archive](doc/archive/THANKS.md).
+ The AzerothCore mod-playerbots project, where the playerbots module comes from.

BotLife is free software under the GNU General Public License, version 2 or (at your option) any later version. See [COPYING](COPYING.md).
