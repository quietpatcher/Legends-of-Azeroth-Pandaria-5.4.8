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

// Test of the recruiter's talk without a server. The name ends in .cc so that the build of the modules skips it.
// g++ -std=c++17 -Wall -Wextra -Werror -I../src guild_recruiter_talk_test.cc ../src/GuildRecruiterTalk.cpp -o /tmp/talk_test && /tmp/talk_test

#include "GuildRecruiterTalk.h"

#include <cstdio>
#include <functional>
#include <set>
#include <utility>

using namespace guildrecruiter;

static int checks = 0;
static int failures = 0;

#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static GuildInfo MakeGuild(uint32_t id, Team team, Kind kind, uint32_t real, uint32_t online)
{
    GuildInfo g;
    g.id = id;
    g.name = "Guild" + std::to_string(id);
    g.description = "Sentence.";
    g.kind = kind;
    g.team = team;
    g.open = true;
    g.members = 160;
    g.realPlayers = real;
    g.online = online;
    return g;
}

static Catalog MakeCatalog(Team side)
{
    Catalog c;
    c.recruiter = side;
    c.memberLimit = 1000;
    c.kinds = { Kind::Casual };
    c.guilds.push_back(MakeGuild(501, Team::Alliance, Kind::Casual, 5, 99));   // closed, must never show up
    c.guilds.back().open = false;
    c.guilds.push_back(MakeGuild(502, Team::Alliance, Kind::Casual, 1, 50));
    c.guilds.push_back(MakeGuild(503, Team::Alliance, Kind::Casual, 0, 90));
    c.guilds.push_back(MakeGuild(504, Team::Alliance, Kind::Casual, 0, 10));
    c.guilds.push_back(MakeGuild(505, Team::Alliance, Kind::Casual, 0, 40));
    c.guilds.push_back(MakeGuild(506, Team::Alliance, Kind::Raiding, 3, 80));  // a kind that is off
    c.guilds.push_back(MakeGuild(510, Team::Horde, Kind::Casual, 0, 30));
    c.guilds.push_back(MakeGuild(511, Team::Horde, Kind::Casual, 0, 60));
    return c;
}

static Applicant MakePlayer(Team team)
{
    Applicant a;
    a.team = team;
    a.level = 5;
    return a;
}

static GuildInfo& Get(Catalog& c, uint32_t id)
{
    for (GuildInfo& g : c.guilds)
        if (g.id == id)
            return g;
    static GuildInfo none;
    return none;
}

static Page Choose(Applicant const& a, Catalog const& c, Page const& p, std::size_t i)
{
    CHECK(i < p.options.size());
    return i < p.options.size() ? Select(a, c, p.options[i].sender, p.options[i].action) : Page();
}

static uint32_t OfferedId(Option const& o) { return o.action >> 8; }

// every page that can be reached by clicking; calls visit for each with the number of questions asked on the way
static std::size_t Walk(Applicant const& a, Catalog const& c, std::function<void(Page const&, int)> visit)
{
    std::set<std::pair<uint32_t, uint32_t>> seen;
    std::function<void(Page const&, int)> go = [&](Page const& p, int questions)
    {
        if (p.text == Text::AskKind || p.text == Text::AskCompany || p.text == Text::AskActivity)
            ++questions;
        visit(p, questions);
        for (Option const& o : p.options)
            if (seen.insert({ o.sender, o.action }).second)
                go(Select(a, c, o.sender, o.action), o.text == "Let me answer again." || o.text == "Which other guilds are there?" ? 0 : questions);
    };
    go(Hello(a, c), 0);
    return seen.size();
}

static Page ToConfirm(Applicant const& a, Catalog const& c)
{
    Page p = Choose(a, c, Hello(a, c), 0);
    p = Choose(a, c, p, 0);
    p = Choose(a, c, p, 0);
    return Choose(a, c, p, 0);
}

int main()
{
    // the normal way: one kind, so its question is skipped; then company, activity, offers, confirm, join
    for (Team team : { Team::Alliance, Team::Horde })
    {
        Catalog c = MakeCatalog(team);
        Applicant a = MakePlayer(team);
        Page p = Hello(a, c);
        CHECK(p.text == Text::Welcome && p.options.size() == 2);
        p = Choose(a, c, p, 0);
        CHECK(p.text == Text::AskCompany && p.options.size() == 3);
        p = Choose(a, c, p, 0);
        CHECK(p.text == Text::AskActivity && p.options.size() == 3);
        p = Choose(a, c, p, 0);
        CHECK(p.text == (team == Team::Alliance ? Text::Offers : Text::OffersNoPlayers));
        CHECK(p.options.size() == (team == Team::Alliance ? 5u : 4u));
        uint32_t const wanted = team == Team::Alliance ? 502 : 511;    // a real player first, then the busiest
        CHECK(OfferedId(p.options[0]) == wanted);
        p = Choose(a, c, p, 0);
        CHECK(p.text == Text::Confirm && !p.joinGuild);
        p = Choose(a, c, p, 0);
        CHECK(p.joinGuild == wanted);
    }

    // the order follows the answers; the headcount is right
    {
        Catalog c = MakeCatalog(Team::Alliance);
        Applicant a = MakePlayer(Team::Alliance);
        Page company = Choose(a, c, Hello(a, c), 0);
        Page busy = Choose(a, c, Choose(a, c, company, 1), 0);
        Page quiet = Choose(a, c, Choose(a, c, company, 1), 1);
        CHECK(OfferedId(busy.options[0]) == 503 && OfferedId(busy.options[1]) == 505 && OfferedId(busy.options[2]) == 504);
        CHECK(OfferedId(quiet.options[0]) == 504 && OfferedId(quiet.options[1]) == 505 && OfferedId(quiet.options[2]) == 503);
        CHECK(busy.options[0].text == "Guild503: Sentence. (160 members, no real players yet)");
        Page players = Choose(a, c, Choose(a, c, company, 0), 0);
        CHECK(players.options[0].text == "Guild502: Sentence. (160 members, 1 of them a real player)");
        Get(c, 502).realPlayers = 2;
        players = Choose(a, c, Choose(a, c, company, 0), 0);
        CHECK(players.options[0].text == "Guild502: Sentence. (160 members, 2 of them real players)");
    }

    // every page: never a closed guild, a kind that is off or the other side; at most three questions; always a way out
    for (int kinds = 1; kinds <= 2; ++kinds)
        for (Team team : { Team::Alliance, Team::Horde })
        {
            Catalog c = MakeCatalog(team);
            if (kinds == 2)
            {
                c.kinds.insert(Kind::Dungeons);
                c.guilds.push_back(MakeGuild(507, Team::Alliance, Kind::Dungeons, 0, 5));
                c.guilds.push_back(MakeGuild(512, Team::Horde, Kind::Dungeons, 0, 5));
            }
            bool kindAsked = false;
            std::set<uint32_t> joined;
            std::size_t const pages = Walk(MakePlayer(team), c, [&](Page const& p, int questions)
            {
                CHECK(questions <= 3);
                kindAsked = kindAsked || p.text == Text::AskKind;
                if (p.joinGuild)
                    joined.insert(p.joinGuild);
                if (p.close || p.joinGuild)
                    return;
                CHECK(!p.options.empty());
                CHECK(Select(MakePlayer(team), c, p.options.back().sender, p.options.back().action).close);
                std::size_t offers = 0;
                for (Option const& o : p.options)
                {
                    offers += OfferedId(o) && p.text != Text::Confirm;
                    CHECK(OfferedId(o) != 501 && OfferedId(o) != 506);
                    CHECK(o.text.find("aid") == std::string::npos && o.text.find("attleground") == std::string::npos);
                    CHECK(kinds == 2 || o.text.find("ungeon") == std::string::npos);
                }
                CHECK(offers <= MAX_OFFERS);
            });
            CHECK(pages > 10);
            CHECK(kindAsked == (kinds == 2));
            for (uint32_t id : joined)
                CHECK(Get(c, id).team == team && id != 501 && id != 506);
            CHECK(joined.size() >= 2);
        }

    // an enabled kind without a guild of the own side is no answer
    {
        Catalog c = MakeCatalog(Team::Horde);
        c.kinds.insert(Kind::Raiding);      // only guild 6, Alliance
        Applicant a = MakePlayer(Team::Horde);
        CHECK(Choose(a, c, Hello(a, c), 0).text == Text::AskCompany);
    }

    // refused before the talk starts
    {
        Catalog c = MakeCatalog(Team::Alliance);
        Applicant a = MakePlayer(Team::Alliance);
        a.inGuild = true;
        CHECK(Hello(a, c).text == Text::HasGuild);
        a = MakePlayer(Team::Horde);
        CHECK(Hello(a, c).text == Text::WrongFaction);
        a = MakePlayer(Team::Neutral);
        CHECK(Hello(a, c).text == Text::Undecided);
        a = MakePlayer(Team::Alliance);
        a.bot = true;
        CHECK(Hello(a, c).close && Hello(a, c).options.empty());
        Catalog empty = c;
        empty.guilds.clear();
        CHECK(Hello(MakePlayer(Team::Alliance), empty).text == Text::NoGuilds);
        empty = c;
        empty.kinds.clear();
        CHECK(Hello(MakePlayer(Team::Alliance), empty).text == Text::NoGuilds);
        for (GuildInfo& g : c.guilds)
            g.minLevel = 10;
        CHECK(Hello(MakePlayer(Team::Alliance), c).text == Text::LowLevel);
    }

    // something changes between the confirmation and the click: no membership
    {
        struct Case { char const* what; std::function<void(Applicant&, Catalog&)> change; bool close; Text text; };
        Case const cases[] =
        {
            { "gone",       [](Applicant&, Catalog& c) { c.guilds.erase(c.guilds.begin() + 1); }, false, Text::NotAvailable },
            { "closed",     [](Applicant&, Catalog& c) { Get(c, 502).open = false; }, false, Text::NotAvailable },
            { "full",       [](Applicant&, Catalog& c) { Get(c, 502).members = 1000; }, false, Text::NotAvailable },
            { "kind off",   [](Applicant&, Catalog& c) { c.kinds.clear(); }, false, Text::NotAvailable },
            { "other side", [](Applicant&, Catalog& c) { Get(c, 502).team = Team::Horde; }, false, Text::NotAvailable },
            { "level",      [](Applicant&, Catalog& c) { Get(c, 502).minLevel = 20; }, false, Text::LowLevel },
            { "has guild",  [](Applicant& a, Catalog&) { a.inGuild = true; }, false, Text::HasGuild },
            { "joined",     [](Applicant& a, Catalog&) { a.lastJoin = a.now = 5000000; }, false, Text::TooSoon },
            { "account",    [](Applicant& a, Catalog&) { a.now = 5000000; a.accountJoins = { a.now, a.now }; }, false, Text::AccountTooSoon },
            { "bot",        [](Applicant& a, Catalog&) { a.bot = true; }, true, Text::Welcome },
        };
        for (Case const& test : cases)
        {
            Catalog c = MakeCatalog(Team::Alliance);
            Applicant a = MakePlayer(Team::Alliance);
            Page const confirm = ToConfirm(a, c);
            CHECK(confirm.text == Text::Confirm);
            CHECK(Choose(a, c, confirm, 0).joinGuild == 502);
            test.change(a, c);
            Page const p = Choose(a, c, confirm, 0);
            if (p.joinGuild || p.close != test.close || p.text != test.text)
                std::printf("case: %s\n", test.what);
            CHECK(!p.joinGuild && p.close == test.close && p.text == test.text);
        }
    }

    // one join in 24 hours, whichever guild it was
    {
        int64_t const day = 24 * 60 * 60;
        int64_t const joined = 1700000000;
        Catalog c = MakeCatalog(Team::Alliance);
        Applicant a = MakePlayer(Team::Alliance);
        a.now = joined;
        Page const confirm = ToConfirm(a, c);       // never joined before
        CHECK(Choose(a, c, confirm, 0).joinGuild == 502);
        a.lastJoin = joined;
        struct { int64_t after; bool wait; } const times[] =
            { { 0, true }, { 1, true }, { day - 1, true }, { day, false }, { day + 1, false }, { 30 * day, false },
              { -1, true }, { -day, true }, { -day - 1, false } };     // the clock was set back
        for (auto const& t : times)
        {
            a.now = joined + t.after;
            CHECK(MustWait(a.lastJoin, a.now) == t.wait);
            CHECK(Hello(a, c).text == (t.wait ? Text::TooSoon : Text::Welcome));
            Page const p = Choose(a, c, confirm, 0);
            CHECK(p.joinGuild == (t.wait ? 0u : 502u));
            for (uint32_t id : { 502u, 503u, 504u, 505u })
                CHECK(Check(a, c, id) == (t.wait ? Verdict::TooSoon : Verdict::Ok));
        }
        a.now = joined + 1;
        a.inGuild = true;
        CHECK(Hello(a, c).text == Text::HasGuild);
        CHECK(!MustWait(0, 0) && !MustWait(0, 100));
    }

    // two joins in 24 hours for an account, whatever happens to its characters
    {
        int64_t const day = 24 * 60 * 60;
        int64_t const t = 1700000000;
        Catalog c = MakeCatalog(Team::Alliance);
        JoinLedger ledger;
        auto ask = [&](uint32_t character, uint32_t account, int64_t now)
        {
            Applicant a = MakePlayer(Team::Alliance);
            a.now = now;
            a.lastJoin = ledger.LastJoin(character);
            a.accountJoins = ledger.AccountJoins(account);
            CHECK((Hello(a, c).text == Text::Welcome) == (Check(a, c, 502) == Verdict::Ok));
            return Check(a, c, 502);
        };
        CHECK(ask(101, 7, t) == Verdict::Ok);
        ledger.Add(101, 7, t);
        CHECK(ask(101, 7, t + 10) == Verdict::TooSoon);
        CHECK(ask(102, 7, t + 10) == Verdict::Ok);              // the second character may
        ledger.Add(102, 7, t + 100);
        CHECK(ask(102, 7, t + 200) == Verdict::TooSoon);
        CHECK(ask(103, 7, t + 200) == Verdict::AccountTooSoon); // the third may not
        CHECK(ask(201, 8, t + 200) == Verdict::Ok);             // another account may

        // deleting makes no room, also not with the old id again; that id is free for another account
        ledger.ForgetCharacter(101);
        ledger.ForgetCharacter(102);
        CHECK(ask(103, 7, t + 200) == Verdict::AccountTooSoon);
        CHECK(ask(101, 7, t + 200) == Verdict::AccountTooSoon);
        CHECK(ask(101, 8, t + 200) == Verdict::Ok);
        CHECK(ledger.LastJoin(0) == 0);
        ledger.Prune(t + 200);
        CHECK(ledger.Size() == 2);

        // 24 hours after the first join there is room for one, not for two
        CHECK(ask(103, 7, t + day - 1) == Verdict::AccountTooSoon);
        CHECK(ask(103, 7, t + day) == Verdict::Ok);
        ledger.Prune(t + day);
        CHECK(ledger.Size() == 1);
        ledger.Add(103, 7, t + day);
        CHECK(ask(104, 7, t + day + 1) == Verdict::AccountTooSoon);
        CHECK(ask(104, 7, t + day + 100) == Verdict::Ok);
        ledger.Prune(t + 3 * day);
        CHECK(ledger.Size() == 0);
    }

    // all-round PvE is an answer only when it is enabled
    {
        Catalog c = MakeCatalog(Team::Alliance);
        c.guilds.push_back(MakeGuild(508, Team::Alliance, Kind::Pve, 0, 5));
        Applicant a = MakePlayer(Team::Alliance);
        CHECK(Choose(a, c, Hello(a, c), 0).text == Text::AskCompany && Check(a, c, 508) == Verdict::NotOffered);
        c.kinds.insert(Kind::Pve);
        CHECK(Choose(a, c, Hello(a, c), 0).text == Text::AskKind && Check(a, c, 508) == Verdict::Ok);
    }

    // numbers that no option has: no crash and never a guild that may not be joined
    {
        Catalog c = MakeCatalog(Team::Alliance);
        Applicant a = MakePlayer(Team::Alliance);
        CHECK(Select(a, c, 0, 0).text == Text::Welcome);
        for (uint32_t step = 0; step < 256; ++step)
            for (uint32_t id : { 0u, 501u, 502u, 506u, 510u, 999u, 0xFFFFFFu })
                for (uint32_t sender : { 0u, 1u, 0x010101u, 0x020202u, 0xFFFFFFFFu })
                {
                    Page const p = Select(a, c, sender, step | id << 8);
                    CHECK(!p.joinGuild || p.joinGuild == 502);
                }
    }

    // the last page, and the names of the table
    CHECK(Result(true).text == Text::Joined && Result(false).text == Text::Failed);
    CHECK(KindFromName("casual") == Kind::Casual && KindFromName("raiding") == Kind::Raiding && KindFromName("pve") == Kind::Pve && KindFromName("Casual?") == Kind::None);

    std::printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
