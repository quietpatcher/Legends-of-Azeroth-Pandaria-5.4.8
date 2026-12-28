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

#include "GuildRecruiterTalk.h"

#include <algorithm>

namespace guildrecruiter
{
namespace
{
    // What the player did last. An unknown number starts the talk again; 0 is what the server hands over when the
    // option does not exist.
    enum class Step : uint32_t { None, Start, AnsweredKind, AnsweredCompany, AnsweredActivity, Pick, Join, Leave };

    struct Answers
    {
        Kind kind = Kind::None;
        Company company = Company::None;
        Activity activity = Activity::None;
    };

    uint32_t Pack(Answers const& a)
    {
        return uint32_t(a.kind) | uint32_t(a.company) << 8 | uint32_t(a.activity) << 16;
    }

    template<class E>
    E Unpack(uint32_t sender, uint32_t shift)
    {
        uint32_t const value = (sender >> shift) & 0xFF;
        return value < uint32_t(E::Max) ? E(value) : E::None;
    }

    Answers Unpack(uint32_t sender)
    {
        Answers a;
        a.kind = Unpack<Kind>(sender, 0);
        a.company = Unpack<Company>(sender, 8);
        a.activity = Unpack<Activity>(sender, 16);
        return a;
    }

    // the guild id shares the action with the step
    constexpr uint32_t MAX_GUILD_ID = 0xFFFFFF;

    Option MakeOption(std::string text, Answers const& answers, Step step, uint32_t guildId = 0)
    {
        return { std::move(text), Pack(answers), uint32_t(step) | guildId << 8 };
    }

    Option NotNow()
    {
        return MakeOption("Not now.", Answers(), Step::Leave);
    }

    Page Say(Text text)
    {
        Page page;
        page.text = text;
        return page;
    }

    Page SayAndLeave(Text text)
    {
        Page page = Say(text);
        page.options.push_back(MakeOption("Goodbye.", Answers(), Step::Leave));
        return page;
    }

    GuildInfo const* Find(Catalog const& catalog, uint32_t guildId)
    {
        for (GuildInfo const& guild : catalog.guilds)
            if (guild.id == guildId)
                return &guild;
        return nullptr;
    }

    // the guilds this player can join now; of one kind, or of every kind
    std::vector<GuildInfo const*> Joinable(Applicant const& who, Catalog const& catalog, Kind kind)
    {
        std::vector<GuildInfo const*> guilds;
        for (GuildInfo const& guild : catalog.guilds)
            if ((kind == Kind::None || guild.kind == kind) && Check(who, catalog, guild.id) == Verdict::Ok)
                guilds.push_back(&guild);
        return guilds;
    }

    std::vector<Kind> JoinableKinds(Applicant const& who, Catalog const& catalog)
    {
        std::set<Kind> kinds;
        for (GuildInfo const* guild : Joinable(who, catalog, Kind::None))
            kinds.insert(guild->kind);
        return { kinds.begin(), kinds.end() };
    }

    char const* KindAnswer(Kind kind)
    {
        switch (kind)
        {
            case Kind::Casual:   return "Take it easy: quest, chat and level at my own pace.";
            case Kind::Dungeons: return "Run dungeons with the guild.";
            case Kind::Pve:      return "A bit of everything against the monsters of this world: quests, dungeons and raids.";
            case Kind::Pvp:      return "Fight other players in battlegrounds.";
            case Kind::Raiding:  return "Raid.";
            default:             return "";
        }
    }

    // "160 members, 2 of them real players"
    std::string Headcount(GuildInfo const& guild)
    {
        std::string text = std::to_string(guild.members) + (guild.members == 1 ? " member, " : " members, ");
        if (!guild.realPlayers)
            return text + "no real players yet";
        if (guild.realPlayers >= guild.members)
            return text + (guild.members == 1 ? "a real player" : "all of them real players");
        return text + std::to_string(guild.realPlayers) + (guild.realPlayers == 1 ? " of them a real player" : " of them real players");
    }

    // nothing to offer to this player at all: why
    Text NothingToOffer(Applicant const& who, Catalog const& catalog)
    {
        for (GuildInfo const& guild : catalog.guilds)
            if (Check(who, catalog, guild.id) == Verdict::LowLevel)
                return Text::LowLevel;
        return Text::NoGuilds;
    }

    Page AskCompany(Answers answers)
    {
        Page page = Say(Text::AskCompany);
        answers.company = Company::Players;
        page.options.push_back(MakeOption("I would like to meet other players.", answers, Step::AnsweredCompany));
        answers.company = Company::Bots;
        page.options.push_back(MakeOption("Just bots is fine.", answers, Step::AnsweredCompany));
        page.options.push_back(NotNow());
        return page;
    }

    Page AskActivity(Answers answers)
    {
        Page page = Say(Text::AskActivity);
        answers.activity = Activity::Busy;
        page.options.push_back(MakeOption("Most days. I like a busy guild.", answers, Step::AnsweredActivity));
        answers.activity = Activity::Quiet;
        page.options.push_back(MakeOption("Now and then. I like a quiet guild.", answers, Step::AnsweredActivity));
        page.options.push_back(NotNow());
        return page;
    }

    // the first question; skipped when there is only one kind to choose
    Page AskKind(Applicant const& who, Catalog const& catalog)
    {
        std::vector<Kind> const kinds = JoinableKinds(who, catalog);
        if (kinds.empty())
            return SayAndLeave(NothingToOffer(who, catalog));

        Answers answers;
        if (kinds.size() == 1)
        {
            answers.kind = kinds.front();
            return AskCompany(answers);
        }

        Page page = Say(Text::AskKind);
        for (Kind kind : kinds)
        {
            answers.kind = kind;
            page.options.push_back(MakeOption(KindAnswer(kind), answers, Step::AnsweredKind));
        }
        page.options.push_back(NotNow());
        return page;
    }

    Page StartAgain(Text text)
    {
        Page page = Say(text);
        page.options.push_back(MakeOption("Which other guilds are there?", Answers(), Step::Start));
        page.options.push_back(NotNow());
        return page;
    }

    Page Offers(Applicant const& who, Catalog const& catalog, Answers const& answers)
    {
        std::vector<GuildInfo const*> guilds = Joinable(who, catalog, answers.kind);
        if (guilds.empty())
            return StartAgain(Text::NotAvailable);

        std::sort(guilds.begin(), guilds.end(), [&answers](GuildInfo const* a, GuildInfo const* b)
        {
            if (a->realPlayers != b->realPlayers && answers.company != Company::None)
                return answers.company == Company::Players ? a->realPlayers > b->realPlayers : a->realPlayers < b->realPlayers;
            if (a->online != b->online && answers.activity != Activity::None)
                return answers.activity == Activity::Busy ? a->online > b->online : a->online < b->online;
            return a->id < b->id;
        });
        if (guilds.size() > MAX_OFFERS)
            guilds.resize(MAX_OFFERS);

        bool const noPlayers = answers.company == Company::Players && !guilds.front()->realPlayers;
        Page page = Say(noPlayers ? Text::OffersNoPlayers : Text::Offers);
        for (GuildInfo const* guild : guilds)
            page.options.push_back(MakeOption(guild->name + ": " + guild->description + " (" + Headcount(*guild) + ")",
                answers, Step::Pick, guild->id));
        page.options.push_back(MakeOption("Let me answer again.", Answers(), Step::Start));
        page.options.push_back(NotNow());
        return page;
    }

    Page Refuse(Verdict verdict)
    {
        switch (verdict)
        {
            case Verdict::Undecided:    return SayAndLeave(Text::Undecided);
            case Verdict::WrongFaction: return SayAndLeave(Text::WrongFaction);
            case Verdict::HasGuild:     return SayAndLeave(Text::HasGuild);
            case Verdict::TooSoon:      return SayAndLeave(Text::TooSoon);
            case Verdict::AccountTooSoon: return SayAndLeave(Text::AccountTooSoon);
            case Verdict::LowLevel:     return StartAgain(Text::LowLevel);
            case Verdict::NotOffered:
            case Verdict::Full:         return StartAgain(Text::NotAvailable);
            default:
            {
                Page page;
                page.close = true;
                return page;
            }
        }
    }

    // what holds for every guild
    Verdict CheckApplicant(Applicant const& who, Catalog const& catalog)
    {
        if (who.bot)
            return Verdict::Bot;
        if (who.team == Team::Neutral)
            return Verdict::Undecided;
        if (who.team != catalog.recruiter)
            return Verdict::WrongFaction;
        if (who.inGuild)
            return Verdict::HasGuild;
        if (MustWait(who.lastJoin, who.now))
            return Verdict::TooSoon;
        auto const counts = [&who](int64_t joined) { return MustWait(joined, who.now); };
        std::size_t const joins = std::size_t(std::count_if(who.accountJoins.begin(), who.accountJoins.end(), counts));
        return joins >= MAX_ACCOUNT_JOINS ? Verdict::AccountTooSoon : Verdict::Ok;
    }
}

Kind KindFromName(std::string const& name)
{
    if (name == "casual")
        return Kind::Casual;
    if (name == "dungeons")
        return Kind::Dungeons;
    if (name == "pve")
        return Kind::Pve;
    if (name == "pvp")
        return Kind::Pvp;
    if (name == "raiding")
        return Kind::Raiding;
    return Kind::None;
}

bool MustWait(int64_t lastJoin, int64_t now)
{
    // a time more than the wait ahead of now comes from a wrong clock and must not lock anybody out
    return lastJoin > 0 && now < lastJoin + JOIN_WAIT_SECONDS && lastJoin <= now + JOIN_WAIT_SECONDS;
}

void JoinLedger::Add(uint32_t character, uint32_t account, int64_t time)
{
    _joins.push_back({ character, account, time });
}

void JoinLedger::ForgetCharacter(uint32_t character)
{
    for (Join& join : _joins)
        if (join.character == character)
            join.character = 0;
}

void JoinLedger::Prune(int64_t now)
{
    _joins.erase(std::remove_if(_joins.begin(), _joins.end(), [now](Join const& join) { return !MustWait(join.time, now); }), _joins.end());
}

int64_t JoinLedger::LastJoin(uint32_t character) const
{
    int64_t last = 0;
    if (character)
        for (Join const& join : _joins)
            if (join.character == character)
                last = std::max(last, join.time);
    return last;
}

std::vector<int64_t> JoinLedger::AccountJoins(uint32_t account) const
{
    std::vector<int64_t> times;
    for (Join const& join : _joins)
        if (join.account == account)
            times.push_back(join.time);
    return times;
}

Verdict Check(Applicant const& who, Catalog const& catalog, uint32_t guildId)
{
    Verdict const verdict = CheckApplicant(who, catalog);
    if (verdict != Verdict::Ok)
        return verdict;
    if (!guildId || guildId > MAX_GUILD_ID)
        return Verdict::NotOffered;
    GuildInfo const* guild = Find(catalog, guildId);
    if (!guild || !guild->open || guild->team != who.team || guild->kind == Kind::None || !catalog.kinds.count(guild->kind))
        return Verdict::NotOffered;
    if (guild->members >= catalog.memberLimit)
        return Verdict::Full;
    return who.level < guild->minLevel ? Verdict::LowLevel : Verdict::Ok;
}

Page Hello(Applicant const& who, Catalog const& catalog)
{
    Verdict const verdict = CheckApplicant(who, catalog);
    if (verdict != Verdict::Ok)
        return Refuse(verdict);
    if (Joinable(who, catalog, Kind::None).empty())
        return SayAndLeave(NothingToOffer(who, catalog));

    Page page = Say(Text::Welcome);
    page.options.push_back(MakeOption("Help me find a guild.", Answers(), Step::Start));
    page.options.push_back(NotNow());
    return page;
}

Page Select(Applicant const& who, Catalog const& catalog, uint32_t sender, uint32_t action)
{
    Step const step = Step(action & 0xFF);
    uint32_t const guildId = action >> 8;
    Answers const answers = Unpack(sender);

    if (step == Step::Leave)
    {
        Page page;
        page.close = true;
        return page;
    }

    Verdict const verdict = CheckApplicant(who, catalog);
    if (verdict != Verdict::Ok)
        return Refuse(verdict);

    switch (step)
    {
        case Step::Start:
            return AskKind(who, catalog);
        case Step::AnsweredKind:
            return AskCompany(answers);
        case Step::AnsweredCompany:
            return AskActivity(answers);
        case Step::AnsweredActivity:
            return Offers(who, catalog, answers);
        case Step::Pick:
        {
            Verdict const pick = Check(who, catalog, guildId);
            if (pick != Verdict::Ok)
                return Refuse(pick);
            Page page = Say(Text::Confirm);
            page.options.push_back(MakeOption("Yes, sign me up with " + Find(catalog, guildId)->name + ".", answers, Step::Join, guildId));
            page.options.push_back(MakeOption("Show me the list again.", answers, Step::AnsweredActivity));
            page.options.push_back(NotNow());
            return page;
        }
        case Step::Join:
        {
            Verdict const join = Check(who, catalog, guildId);
            if (join != Verdict::Ok)
                return Refuse(join);
            Page page;
            page.joinGuild = guildId;
            return page;
        }
        default:
            return Hello(who, catalog);
    }
}

Page Result(bool joined)
{
    return SayAndLeave(joined ? Text::Joined : Text::Failed);
}
}
