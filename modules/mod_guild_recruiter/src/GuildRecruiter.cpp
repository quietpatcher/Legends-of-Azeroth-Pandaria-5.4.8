/*
 * This file is part of the guild recruiters, a module for the Legends of Azeroth Pandaria Project (LoA-Pandaria-Playerbots by
 * 1LineAtaTime).
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * Guild recruiters
 *
 * The recruiters 990014 (Alliance) and 990015 (Horde) stand where the starting zones end. They ask up to three
 * questions, name two or three guilds of the player's faction and add the player to the one that is chosen and
 * confirmed. This file only connects the talk (GuildRecruiterTalk.h) to the server.
 *
 * The guilds on offer are in the characters database: guild_recruiter_guild has a row per guild id, and
 * guild_recruiter_kind says which kinds of guild may be offered at all. ".reload config" reads both again.
 * GuildRecruiter.Enable (worldserver.conf) switches it on; without that the tables are not read and no guild is offered.
 * guild_recruiter_join keeps who joined through a recruiter and when: once in 24 hours for a character, twice
 * for all characters of an account together.
 *
 * The quests 99104 and 99105 only point the player to the recruiter; handing one in changes nothing about the guild.
 * Bots do not get the quests (the condition below).
 *
 * Gossip packets are handled on the world thread, where guilds may be changed.
 * Data: sql/guild_recruiter_world.sql and sql/guild_recruiter_characters.sql.
 */

#include "CharacterCache.h"
#include "Chat.h"
#include "ConditionMgr.h"
#include "Config.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Guild.h"
#include "GuildMgr.h"
#include "GuildRecruiterTalk.h"
#include "Log.h"
#include "Player.h"
#include "QuestDef.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "WorldSession.h"

#ifdef PLAYERBOTS
#include "PlayerbotAIConfig.h"
#endif

#include <atomic>
#include <map>
#include <unordered_map>

namespace talk = guildrecruiter;

namespace
{
    enum GuildRecruiter
    {
        NPC_RECRUITER_ALLIANCE    = 990014,
        NPC_TEXT_FIRST            = 9900100    // plus talk::Text
    };

    struct Headcount
    {
        uint32 realPlayers = 0;
        uint32 online = 0;
    };

    time_t const HEADCOUNT_AGE = 5 * MINUTE;

    // World thread only: all of it is read and written from gossip packets of real players and world script hooks.
    std::map<uint32, talk::GuildInfo> recruiting;           // guild id -> what the table says
    std::set<talk::Kind> enabledKinds;
    std::unordered_map<uint32, Headcount> headcounts;
    time_t headcountTime = 0;
    talk::JoinLedger joins;
    std::atomic<bool> enabled{false};                       // GuildRecruiter.Enable; the condition of the quests reads it on map threads
    bool tablesPresent = false;                             // the core stops on any query on a missing table
    bool joinsLoaded = false;

    // Once per start: after that the memory is ahead of the database. A character that is gone frees its id, which is
    // given out again after a restart, but its join keeps counting for the account until it is old.
    void LoadJoins()
    {
        if (joinsLoaded)
            return;
        joinsLoaded = true;
        if (QueryResult result = CharacterDatabase.Query("SELECT c.guid, j.account, j.jointime FROM guild_recruiter_join j "
            "LEFT JOIN characters c ON c.guid = j.guid AND c.account = j.account"))
            do
            {
                Field* fields = result->Fetch();
                joins.Add(fields[0].GetUInt32(), fields[1].GetUInt32(), fields[2].GetUInt32());
            } while (result->NextRow());
        joins.Prune(GameTime::GetGameTime());
        CharacterDatabase.Execute("UPDATE guild_recruiter_join j LEFT JOIN characters c ON c.guid = j.guid AND c.account = j.account "
            "SET j.guid = 0 WHERE c.guid IS NULL");
    }

    void RememberJoin(uint32 guid, uint32 account)
    {
        time_t const now = GameTime::GetGameTime();
        joins.Prune(now);
        joins.Add(guid, account, now);
        uint32 const wait = uint32(talk::JOIN_WAIT_SECONDS);
        CharacterDatabase.PExecute("DELETE FROM guild_recruiter_join WHERE jointime <= %u OR jointime > %u", uint32(now) - wait, uint32(now) + wait);
        CharacterDatabase.PExecute("INSERT INTO guild_recruiter_join (guid, account, jointime) VALUES (%u, %u, %u)", guid, account, uint32(now));
    }

    // only the character: the row stays for the account
    void ForgetCharacter(ObjectGuid guid)
    {
        joins.ForgetCharacter(guid.GetCounter());
        if (tablesPresent)
            CharacterDatabase.PExecute("UPDATE guild_recruiter_join SET guid = 0 WHERE guid = %u", uint32(guid.GetCounter()));
    }

    void LoadRecruiting()
    {
        recruiting.clear();
        enabledKinds.clear();
        headcountTime = 0;
        tablesPresent = false;
        enabled = sConfigMgr->GetBoolDefault("GuildRecruiter.Enable", false);
        if (!enabled)
            return;

        // without the tables the recruiters have nothing to offer
        QueryResult tables = CharacterDatabase.Query("SELECT COUNT(*) FROM information_schema.tables WHERE table_schema = DATABASE() "
            "AND table_name IN ('guild_recruiter_kind', 'guild_recruiter_guild', 'guild_recruiter_join')");
        tablesPresent = tables && tables->Fetch()[0].GetUInt64() == 3;
        if (!tablesPresent)
        {
            TC_LOG_ERROR("sql.sql", "Guild recruiters: table guild_recruiter_kind, guild_recruiter_guild or guild_recruiter_join is missing, no guild is offered");
            return;
        }
        LoadJoins();

        if (QueryResult result = CharacterDatabase.Query("SELECT kind FROM guild_recruiter_kind WHERE enabled = 1"))
            do
            {
                std::string const name = result->Fetch()[0].GetString();
                talk::Kind const kind = talk::KindFromName(name);
                if (kind == talk::Kind::None)
                    TC_LOG_ERROR("sql.sql", "Table `guild_recruiter_kind` has unknown kind '%s', ignored", name.c_str());
                else
                    enabledKinds.insert(kind);
            } while (result->NextRow());

        if (QueryResult result = CharacterDatabase.Query("SELECT r.guildid, r.kind, r.description, r.minlevel, r.open, "
            "CAST(COALESCE(g.createdate = r.createdate, 0) AS UNSIGNED) FROM guild_recruiter_guild r LEFT JOIN guild g ON g.guildid = r.guildid"))
            do
            {
                Field* fields = result->Fetch();
                talk::GuildInfo guild;
                guild.id = fields[0].GetUInt32();
                std::string const kind = fields[1].GetString();
                guild.kind = talk::KindFromName(kind);
                guild.description = fields[2].GetString();
                guild.minLevel = fields[3].GetUInt8();
                guild.open = fields[4].GetUInt8() != 0;
                if (!guild.id || guild.kind == talk::Kind::None)
                {
                    TC_LOG_ERROR("sql.sql", "Table `guild_recruiter_guild`: guild %u (kind '%s') cannot be offered, ignored", guild.id, kind.c_str());
                    continue;
                }
                // disbanded while the module was off; the id can belong to a new guild by now
                if (!fields[5].GetUInt64())
                {
                    TC_LOG_ERROR("sql.sql", "Table `guild_recruiter_guild`: guild %u does not exist or has another createdate, ignored", guild.id);
                    continue;
                }
                recruiting[guild.id] = guild;
            } while (result->NextRow());

        TC_LOG_INFO("server.loading", ">> Guild recruiters: %u guilds in the table, %u kinds enabled", uint32(recruiting.size()), uint32(enabledKinds.size()));
    }

    bool IsBotAccount(uint32 accountId)
    {
#ifdef PLAYERBOTS
        return sPlayerbotAIConfig->IsInRandomAccountList(accountId);
#else
        (void)accountId;
        return false;
#endif
    }

    // real players and members online per guild; the guild itself does not tell which account a member is on
    void RefreshHeadcounts()
    {
        time_t const now = GameTime::GetGameTime();
        if (headcountTime && now < headcountTime + HEADCOUNT_AGE)
            return;
        headcountTime = now;
        headcounts.clear();
        if (QueryResult result = CharacterDatabase.Query("SELECT gm.guildid, c.account, COUNT(*), CAST(SUM(c.online) AS UNSIGNED) "
            "FROM guild_recruiter_guild r JOIN guild_member gm ON gm.guildid = r.guildid JOIN characters c ON c.guid = gm.guid "
            "GROUP BY gm.guildid, c.account"))
            do
            {
                Field* fields = result->Fetch();
                Headcount& count = headcounts[fields[0].GetUInt32()];
                if (!IsBotAccount(fields[1].GetUInt32()))
                    count.realPlayers += uint32(fields[2].GetUInt64());
                count.online += uint32(fields[3].GetUInt64());
            } while (result->NextRow());
    }

    talk::Team TeamOf(uint8 race)
    {
        if (race == RACE_PANDAREN_NEUTRAL)
            return talk::Team::Neutral;
        return Player::TeamForRace(race) == HORDE ? talk::Team::Horde : talk::Team::Alliance;
    }

    talk::Applicant MakeApplicant(Player* player)
    {
        talk::Applicant who;
        // first of all: a bot can open the talk on a map thread, where the tables in memory must not be read
        who.bot = !player->GetSession() || player->GetSession()->IsBot();
        if (who.bot)
            return who;
        who.inGuild = player->GetGuildId() != 0;
        who.level = player->GetLevel();
        who.team = TeamOf(player->GetRace());
        who.now = GameTime::GetGameTime();
        who.lastJoin = joins.LastJoin(player->GetGUID().GetCounter());
        who.accountJoins = joins.AccountJoins(player->GetSession()->GetAccountId());
        return who;
    }

    talk::Catalog MakeCatalog(Creature const* recruiter)
    {
        talk::Catalog catalog;
        catalog.recruiter = recruiter->GetEntry() == NPC_RECRUITER_ALLIANCE ? talk::Team::Alliance : talk::Team::Horde;
        catalog.memberLimit = GUILD_MEMBERS_LIMIT;
        catalog.kinds = enabledKinds;
        if (!recruiting.empty())
            RefreshHeadcounts();
        for (auto const& row : recruiting)
        {
            Guild* guild = sGuildMgr->GetGuildById(row.first);
            CharacterCacheEntry const* leader = guild ? sCharacterCache->GetCharacterCacheByGuid(guild->GetLeaderGUID()) : nullptr;
            if (!leader)
                continue;
            talk::GuildInfo info = row.second;
            info.name = guild->GetName();
            info.team = TeamOf(leader->Race);
            info.members = guild->GetMembersCount();
            auto count = headcounts.find(row.first);
            if (count != headcounts.end())
            {
                info.realPlayers = count->second.realPlayers;
                info.online = count->second.online;
            }
            catalog.guilds.push_back(info);
        }
        return catalog;
    }

    void Show(Player* player, Creature* creature, talk::Page const& page)
    {
        if (page.close)
        {
            CloseGossipMenuFor(player);
            return;
        }
        for (talk::Option const& option : page.options)
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, option.text, option.sender, option.action);
        SendGossipMenuFor(player, NPC_TEXT_FIRST + uint32(page.text), creature);
    }
}

class npc_guild_recruiter : public CreatureScript
{
public:
    npc_guild_recruiter() : CreatureScript("npc_guild_recruiter") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        talk::Applicant const who = MakeApplicant(player);
        if (who.bot)
            return true;
        ClearGossipMenuFor(player);
        player->PrepareQuestMenu(creature->GetGUID());
        Show(player, creature, talk::Hello(who, MakeCatalog(creature)));
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 sender, uint32 action) override
    {
        talk::Applicant const who = MakeApplicant(player);
        if (who.bot)
            return true;
        ClearGossipMenuFor(player);
        talk::Page page = talk::Select(who, MakeCatalog(creature), sender, action);
        if (page.joinGuild)
        {
            Guild* guild = sGuildMgr->GetGuildById(page.joinGuild);
            bool const joined = guild && guild->AddMember(player->GetGUID());
            if (joined)
            {
                RememberJoin(player->GetGUID().GetCounter(), player->GetSession()->GetAccountId());
                headcountTime = 0;
                TC_LOG_INFO("guild", "Guild recruiter: player %u joined guild %u", player->GetGUID().GetCounter(), page.joinGuild);
            }
            page = talk::Result(joined);
        }
        Show(player, creature, page);
        return true;
    }
};

// The recruiter quests are for real players without a guild. Who has the quest already keeps it after joining a guild:
// the sign above the recruiter that it can be handed in asks this condition as well. Every way in which a bot looks for quests asks
// Player::CanTakeQuest, and that asks this. Runs on map threads too: it only reads the player.
class cond_guild_recruiter : public ConditionScript
{
public:
    cond_guild_recruiter() : ConditionScript("cond_guild_recruiter") { }

    bool OnConditionCheck(Condition const* condition, ConditionSourceInfo& sourceInfo) override
    {
        WorldObject* target = sourceInfo.mConditionTargets[condition->ConditionTarget];
        Player* player = target ? target->ToPlayer() : nullptr;
        if (!player || !player->GetSession() || player->GetSession()->IsBot())
            return false;
        return (enabled && !player->GetGuildId()) || player->GetQuestStatus(condition->SourceEntry) != QUEST_STATUS_NONE;
    }
};

class guild_recruiter_player : public PlayerScript
{
public:
    guild_recruiter_player() : PlayerScript("guild_recruiter_player") { }

    // the id of a deleted character can be given to a new one, which has no wait of its own
    void OnCreate(Player* player) override
    {
        ForgetCharacter(player->GetGUID());
    }

    void OnDelete(ObjectGuid guid) override
    {
        ForgetCharacter(guid);
    }
};

class guild_recruiter_guild : public GuildScript
{
public:
    guild_recruiter_guild() : GuildScript("guild_recruiter_guild") { }

    // The id can be given to a new guild later, which must not be on offer by accident. The row goes even if it is not
    // in memory: it can be ignored, or added after the last time the table was read.
    void OnDisband(Guild* guild) override
    {
        recruiting.erase(guild->GetId());
        if (tablesPresent)
            CharacterDatabase.PExecute("DELETE FROM guild_recruiter_guild WHERE guildid = %u", uint32(guild->GetId()));
    }
};

class guild_recruiter_world : public WorldScript
{
public:
    guild_recruiter_world() : WorldScript("guild_recruiter_world") { }

    void OnStartup() override
    {
        LoadRecruiting();
    }

    void OnConfigLoad(bool reload) override
    {
        if (reload)
            LoadRecruiting();
    }
};

void AddSC_mod_guild_recruiter()
{
    new npc_guild_recruiter();
    new cond_guild_recruiter();
    new guild_recruiter_player();
    new guild_recruiter_guild();
    new guild_recruiter_world();
}
