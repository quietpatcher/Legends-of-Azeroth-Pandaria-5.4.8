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
 * What the guild recruiter says and which guilds it offers. Plain C++17 without server headers, so it can be tested
 * on its own (test/guild_recruiter_talk_test.cc) and used by another server. The caller fills in an Applicant and a
 * Catalog, shows the returned Page, and hands the sender and action of the chosen option back to Select().
 *
 * Nothing is remembered between two pages: the answers travel in the options, and every choice is checked again
 * against the current catalog. So a guild that closed, filled up or vanished in the meantime is never joined.
 */

#ifndef GUILD_RECRUITER_TALK_H
#define GUILD_RECRUITER_TALK_H

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace guildrecruiter
{
    constexpr std::size_t MAX_OFFERS = 3;
    // The daily limits of the guild bank start at zero for every new member. Without this wait a player could leave and
    // join again, here or in another guild, and take the day's share each time.
    constexpr int64_t JOIN_WAIT_SECONDS = 24 * 60 * 60;

    // The same with a new character each time: so many joins in that time for all characters of an account together.
    constexpr std::size_t MAX_ACCOUNT_JOINS = 2;

    // true while a join through a recruiter at lastJoin (unix time, 0 = never) still counts
    bool MustWait(int64_t lastJoin, int64_t now);

    // Who joined through a recruiter and when. A join counts for the account until it is JOIN_WAIT_SECONDS old, also when
    // the character is deleted in the meantime.
    class JoinLedger
    {
    public:
        void Add(uint32_t character, uint32_t account, int64_t time);
        // the character is gone, or its id was given to a new one: the id is free, the join still counts for the account
        void ForgetCharacter(uint32_t character);
        void Prune(int64_t now);

        int64_t LastJoin(uint32_t character) const;                     // 0 = never
        std::vector<int64_t> AccountJoins(uint32_t account) const;
        std::size_t Size() const { return _joins.size(); }

    private:
        struct Join
        {
            uint32_t character;     // 0 = forgotten
            uint32_t account;
            int64_t time;
        };
        std::vector<Join> _joins;
    };

    enum class Team : uint8_t { Neutral, Alliance, Horde };
    enum class Kind : uint8_t { None, Casual, Dungeons, Pve, Pvp, Raiding, Max };
    enum class Company : uint8_t { None, Bots, Players, Max };
    enum class Activity : uint8_t { None, Quiet, Busy, Max };

    // the name of a kind in the table; None for an unknown name
    Kind KindFromName(std::string const& name);

    struct Applicant
    {
        bool bot = false;
        bool inGuild = false;
        uint32_t level = 1;
        Team team = Team::Neutral;
        int64_t lastJoin = 0;       // unix time of the last time a recruiter added this character to a guild
        std::vector<int64_t> accountJoins;      // the same for every character of the account, deleted ones too
        int64_t now = 0;
    };

    struct GuildInfo
    {
        uint32_t id = 0;
        std::string name;
        std::string description;    // one sentence
        Kind kind = Kind::None;
        Team team = Team::Neutral;
        uint32_t minLevel = 1;
        bool open = false;
        uint32_t members = 0;
        uint32_t realPlayers = 0;
        uint32_t online = 0;
    };

    struct Catalog
    {
        Team recruiter = Team::Neutral;     // the side this recruiter works for
        uint32_t memberLimit = 0;           // a guild with this many members is full
        std::set<Kind> kinds;               // the kinds that are switched on
        std::vector<GuildInfo> guilds;      // only guilds that exist
    };

    enum class Verdict : uint8_t { Ok, Bot, Undecided, WrongFaction, HasGuild, TooSoon, AccountTooSoon, NotOffered, Full, LowLevel };

    Verdict Check(Applicant const& who, Catalog const& catalog, uint32_t guildId);

    // The spoken texts; the number is the offset from the first npc_text row, see guild_recruiter_world.sql
    enum class Text : uint8_t
    {
        Welcome      = 1,
        AskKind      = 2,
        AskCompany   = 3,
        AskActivity  = 4,
        Offers       = 5,
        OffersNoPlayers = 6,    // asked for other players, but no fitting guild has any yet
        Confirm      = 7,
        Joined       = 8,
        HasGuild     = 9,
        NoGuilds     = 10,
        LowLevel     = 11,
        NotAvailable = 12,      // the chosen guild closed, filled up or vanished
        WrongFaction = 13,
        Undecided    = 14,
        Failed       = 15,
        TooSoon      = 16,
        AccountTooSoon = 17
    };

    struct Option
    {
        std::string text;
        uint32_t sender = 0;
        uint32_t action = 0;
    };

    struct Page
    {
        bool close = false;         // close the window, there is nothing to show
        Text text = Text::Welcome;
        std::vector<Option> options;
        uint32_t joinGuild = 0;     // add the player to this guild, then show Result()
    };

    Page Hello(Applicant const& who, Catalog const& catalog);
    Page Select(Applicant const& who, Catalog const& catalog, uint32_t sender, uint32_t action);
    // the page after the caller tried to add the player to Page::joinGuild
    Page Result(bool joined);
}

#endif
