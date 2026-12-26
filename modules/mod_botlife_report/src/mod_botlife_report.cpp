/*
 * This file is part of BotLife, a module for the Legends of Azeroth Pandaria Project (LoA-Pandaria-Playerbots by
 * 1LineAtaTime). It builds on the playerbots module, which comes from AzerothCore mod-playerbots.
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
 * In-game bug reports, used by the BotLifeReport addon (modules/mod_botlife_report/addon).
 *
 * .bugreport is a report from any player: a category, the place only when the reporter wants it sent along, and a
 * limit on how often a player account can report. Reports are rows in characters.todo_reports.
 * .bugmine lists the open points a player reported, with the question that is waiting for the reporter, and
 * .bugreply answers it: the answer is a row in characters.todo_replies (a game master can add one to any point).
 * .issue list / show / add give a game master the open points of the realm's bug list.
 *
 * The bug list itself is kept by the realm: whoever maintains it copies the reports worth keeping into
 * characters.todo_issues / todo_notes, by hand or with a job of their own. Nothing leaves the server's database.
 *
 * Both limits are counted in memory per account, filled from the database at startup.
 * The lines for the addon start with "BLR^" and use ^ as separator; the addon hides and parses them.
 */

#include "ScriptMgr.h"
#include "Chat.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "Player.h"
#include "RBAC.h"
#include "Util.h"
#include "WorldSession.h"
#include "utf8.h"
#include <ctime>
#include <deque>
#include <sstream>
#include <unordered_map>

namespace
{
    // auth.rbac_permissions 1900 "Command: issue", linked to role 197 (Gamemaster Commands)
    rbac::RBACPermissions const RBAC_PERM_COMMAND_ISSUE = rbac::RBACPermissions(1900);
    // auth.rbac_permissions 1901 "Command: bugreport", linked to role 199 (Player Commands)
    rbac::RBACPermissions const RBAC_PERM_COMMAND_BUGREPORT = rbac::RBACPermissions(1901);

    uint32 const REPORT_PAUSE_SECONDS = 20;     // between two reports of a player account
    uint32 const REPORT_DAY_LIMIT     = 30;     // reports of a player account in 24 hours
    uint32 const REPLY_PAUSE_SECONDS  = 10;     // between two answers of a player account
    uint32 const MINE_LIMIT           = 15;     // points in .bugmine
    uint32 const MINE_PAUSE_SECONDS  = 3;      // between two .bugmine of a player account
    uint32 const QUERY_PAUSE_SECONDS = 2;      // between two .bugreply lookups of a player account
    size_t const REPORT_TEXT_MAX      = 255;
    size_t const REPORT_CATEGORY_MAX  = 20;
    size_t const REPORT_LONG_MAX      = 1000;   // a report or answer sent in parts
    time_t const MORE_KEEP_SECONDS    = 15;     // the addon sends all parts and the command at once
    uint32 const MORE_MAX_PARTS       = 10;
    size_t const MORE_MAX_ACCOUNTS    = 100;    // accounts with parts waiting at the same moment

    // the parts of a long text per account, until the report or answer arrives. A part does not say which command
    // it belongs to, so every .bugreport and .bugreply uses the parts up, whatever it answers.
    struct PendingText
    {
        std::string text;
        time_t last = 0;
        uint32 parts = 0;
        bool overflow = false;      // a part did not fit: the command must not store what is left
    };
    std::unordered_map<uint32, PendingText> moreParts;

    // forgets old parts and, when the table is still full, the oldest entry
    void MakeRoom(time_t now)
    {
        auto oldest = moreParts.end();
        for (auto it = moreParts.begin(); it != moreParts.end();)
        {
            if (now - it->second.last > MORE_KEEP_SECONDS)
            {
                it = moreParts.erase(it);
                continue;
            }
            if (oldest == moreParts.end() || it->second.last < oldest->second.last)
                oldest = it;
            ++it;
        }
        if (moreParts.size() >= MORE_MAX_ACCOUNTS && oldest != moreParts.end())
            moreParts.erase(oldest);
    }

    // the database refuses a whole row on a broken character, so every bad byte becomes a question mark
    std::string ValidUtf8(std::string const& text)
    {
        std::string valid;
        auto from = text.begin();
        while (from != text.end())
        {
            auto bad = utf8::find_invalid(from, text.end());
            valid.append(from, bad);
            if (bad == text.end())
                break;
            valid += '?';
            from = bad + 1;
        }
        return valid;
    }

    // the addon can cut a long word inside a character: such parts are joined without a space
    std::string Join(std::string const& first, std::string const& next)
    {
        if (first.empty())
            return next;
        if (!next.empty() && (static_cast<unsigned char>(next[0]) & 0xC0) == 0x80)
            return first + next;
        return first + " " + next;
    }

    // when each account reported or replied during the last day, oldest first
    typedef std::unordered_map<uint32, std::deque<time_t>> RecentMap;
    RecentMap recentReports;
    RecentMap recentReplies;
    time_t lastSweep = 0;
    // the last .bugmine and .bugreply of an account that reached the database
    std::unordered_map<uint32, time_t> lastMine;
    std::unordered_map<uint32, time_t> lastReplyQuery;

    // false when the account asked less than pause seconds ago
    bool MayQuery(std::unordered_map<uint32, time_t>& last, uint32 account, uint32 pause)
    {
        time_t now = time(nullptr);
        time_t& previous = last[account];
        if (now - previous < time_t(pause))
            return false;
        previous = now;
        return true;
    }

    void Expire(std::deque<time_t>& times, time_t now)
    {
        while (!times.empty() && now - times.front() >= DAY)
            times.pop_front();
    }

    // once an hour: forget the accounts that did nothing for a day
    void Sweep(RecentMap& recent, time_t now)
    {
        for (auto it = recent.begin(); it != recent.end();)
        {
            Expire(it->second, now);
            if (it->second.empty())
                it = recent.erase(it);
            else
                ++it;
        }
    }

    // a query time is only needed for a few seconds
    void SweepQueries(std::unordered_map<uint32, time_t>& last, time_t now)
    {
        for (auto it = last.begin(); it != last.end();)
        {
            if (now - it->second >= time_t(HOUR))
                it = last.erase(it);
            else
                ++it;
        }
    }

    // answers BLR^X^wait^seconds or BLR^X^limit and returns true when the account has to hold back
    bool Refused(ChatHandler* handler, RecentMap& recent, uint32 account, uint32 pause)
    {
        time_t now = time(nullptr);
        if (now - lastSweep >= HOUR)
        {
            lastSweep = now;
            Sweep(recentReports, now);
            Sweep(recentReplies, now);
            SweepQueries(lastMine, now);
            SweepQueries(lastReplyQuery, now);
        }

        auto it = recent.find(account);
        if (it == recent.end())
            return false;
        std::deque<time_t>& times = it->second;
        Expire(times, now);
        if (!times.empty() && now - times.back() < time_t(pause))
        {
            std::ostringstream wait;
            wait << "BLR^X^wait^" << pause;
            handler->SendSysMessage(wait.str().c_str());
            return true;
        }
        if (times.size() >= REPORT_DAY_LIMIT)
        {
            handler->SendSysMessage("BLR^X^limit");
            return true;
        }
        return false;
    }

    // counted when accepted: the insert itself runs later
    void Count(RecentMap& recent, uint32 account)
    {
        recent[account].push_back(time(nullptr));
    }

    // fills the counters from the database once, so a restart does not lift the limit
    void LoadRecent(RecentMap& recent, char const* table)
    {
        if (QueryResult result = CharacterDatabase.PQuery("SELECT account, UNIX_TIMESTAMP(created) FROM %s "
            "WHERE account <> 0 AND created > NOW() - INTERVAL 1 DAY ORDER BY created", table))
        {
            do
            {
                Field* fields = result->Fetch();
                recent[fields[0].GetUInt32()].push_back(time_t(fields[1].GetUInt64()));
            } while (result->NextRow());
        }
    }

    void DropMore(ChatHandler* handler)
    {
        if (WorldSession* session = handler->GetSession())
            moreParts.erase(session->GetAccountId());
    }

    // the parts sent before, in front of the last part; the parts are used up. tooLong: one of them did not fit
    std::string TakeMore(ChatHandler* handler, std::string const& last, bool& tooLong)
    {
        WorldSession* session = handler->GetSession();
        if (!session)
            return last;
        auto it = moreParts.find(session->GetAccountId());
        if (it == moreParts.end())
            return last;
        PendingText pending = it->second;
        moreParts.erase(it);
        if (time(nullptr) - pending.last > MORE_KEEP_SECONDS)
            return last;
        tooLong = tooLong || pending.overflow;
        return Join(pending.text, last);
    }

    // text inside a protocol line: no separator, no client escape codes, no line breaks
    std::string Clean(std::string text)
    {
        for (char& c : text)
            if (c == '^' || c == '|' || c == '\n' || c == '\r' || c == '\t')
                c = ' ';
        return text;
    }

    std::string Trim(std::string text)
    {
        while (!text.empty() && text.front() == ' ')
            text.erase(text.begin());
        while (!text.empty() && text.back() == ' ')
            text.pop_back();
        return text;
    }

    // a row in characters.todo_reports; the place and the target of the reporter only when withPlace is set
    void StoreReport(ChatHandler* handler, bool withPlace, std::string category, uint32 quest, std::string text)
    {
        uint32 account = 0, zone = 0, area = 0, targetEntry = 0, targetSpawn = 0;
        int32 map = -1;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        std::string name = "console", targetName, phase;
        if (WorldSession* session = handler->GetSession())
        {
            Player* player = session->GetPlayer();
            account = session->GetAccountId();
            name = player->GetName();
            if (withPlace)
            {
                map = int32(player->GetMapId());
                x = player->GetPositionX();
                y = player->GetPositionY();
                z = player->GetPositionZ();
                zone = player->GetZoneId();
                area = player->GetAreaId();
                // the phase of the reporter: what a player sees depends on it
                std::ostringstream ph;
                ph << "mask " << player->GetPhaseMask();
                auto list = [&ph](char const* label, std::set<uint32> const& ids)
                {
                    if (ids.empty())
                        return;
                    ph << "; " << label;
                    char sep = ' ';
                    for (uint32 id : ids)
                    {
                        ph << sep << id;
                        sep = ',';
                    }
                };
                list("phases", player->GetPhases());
                list("terrain swaps", player->GetTerrainSwaps());
                phase = ph.str().substr(0, 250);
                // only a creature: the name of another player is never stored
                if (Unit* target = player->GetSelectedUnit())
                    if (Creature* creature = target->ToCreature(); creature && !creature->IsPet())   // a player names a pet
                    {
                        targetName = creature->GetName();
                        targetEntry = creature->GetEntry();
                        targetSpawn = uint32(creature->GetSpawnId());
                    }
            }
        }

        CharacterDatabase.EscapeString(name);
        CharacterDatabase.EscapeString(targetName);
        CharacterDatabase.EscapeString(category);
        CharacterDatabase.EscapeString(text);
        CharacterDatabase.EscapeString(phase);
        CharacterDatabase.PExecute("INSERT INTO todo_reports (account, name, map, x, y, z, zone, area, target_entry, target_spawn, target_name, quest, category, text, phase) "
            "VALUES (%u, '%s', %i, %f, %f, %f, %u, %u, %u, %u, '%s', %u, '%s', '%s', '%s')",
            account, name.c_str(), map, x, y, z, zone, area, targetEntry, targetSpawn, targetName.c_str(), quest, category.c_str(), text.c_str(), phase.c_str());
    }
}

class botlife_report_issue_commandscript : public CommandScript
{
public:
    botlife_report_issue_commandscript() : CommandScript("botlife_report_issue_commandscript") { }

    std::vector<ChatCommand> GetCommands() const override
    {
        static std::vector<ChatCommand> issueCommandTable =
        {
            { "list",   &HandleIssueList,   RBAC_PERM_COMMAND_ISSUE, Trinity::ChatCommands::Console::Yes },
            { "show",   &HandleIssueShow,   RBAC_PERM_COMMAND_ISSUE, Trinity::ChatCommands::Console::Yes },
            { "add",    &HandleIssueAdd,    RBAC_PERM_COMMAND_ISSUE, Trinity::ChatCommands::Console::Yes },
        };
        static std::vector<ChatCommand> commandTable =
        {
            { "issue",      issueCommandTable,  RBAC_PERM_COMMAND_ISSUE,     Trinity::ChatCommands::Console::Yes },
            { "bugreport",  &HandleBugReport,   RBAC_PERM_COMMAND_BUGREPORT, Trinity::ChatCommands::Console::Yes },
            { "bugmine",    &HandleBugMine,     RBAC_PERM_COMMAND_BUGREPORT, Trinity::ChatCommands::Console::Yes },
            { "bugreply",   &HandleBugReply,    RBAC_PERM_COMMAND_BUGREPORT, Trinity::ChatCommands::Console::Yes },
            { "bugmore",    &HandleBugMore,     RBAC_PERM_COMMAND_BUGREPORT, Trinity::ChatCommands::Console::No },
        };
        return commandTable;
    }

    // .issue list: BLR^B, a BLR^I line per open point, BLR^E^count
    static bool HandleIssueList(ChatHandler* handler, char const* /*args*/)
    {
        handler->SendSysMessage("BLR^B");

        uint32 count = 0;
        if (QueryResult result = CharacterDatabase.PQuery("SELECT id, pct, quest, map, x, y, z, author, area, title FROM todo_issues ORDER BY id"))
        {
            do
            {
                Field* fields = result->Fetch();
                std::ostringstream line;
                line << "BLR^I^" << fields[0].GetUInt32() << '^' << uint32(fields[1].GetUInt8()) << '^' << fields[2].GetUInt32()
                     << '^' << fields[3].GetInt32() << '^' << fields[4].GetFloat() << '^' << fields[5].GetFloat() << '^' << fields[6].GetFloat()
                     << '^' << Clean(fields[7].GetString()) << '^' << Clean(fields[8].GetString()) << '^' << Clean(fields[9].GetString());
                handler->SendSysMessage(line.str().c_str());
                ++count;
            } while (result->NextRow());
        }

        std::ostringstream end;
        end << "BLR^E^" << count;
        handler->SendSysMessage(end.str().c_str());
        return true;
    }

    // .issue show #id: BLR^S^id^status, a BLR^N^id^author^text line per note, BLR^F^id
    static bool HandleIssueShow(ChatHandler* handler, char const* args)
    {
        uint32 id = args ? uint32(atoi(args)) : 0;
        if (!id)
            return false;

        if (QueryResult result = CharacterDatabase.PQuery("SELECT status FROM todo_issues WHERE id = %u", id))
        {
            std::ostringstream line;
            line << "BLR^S^" << id << '^' << Clean(result->Fetch()[0].GetString());
            handler->SendSysMessage(line.str().c_str());
        }

        if (QueryResult result = CharacterDatabase.PQuery("SELECT author, text FROM todo_notes WHERE issue = %u ORDER BY id", id))
        {
            do
            {
                Field* fields = result->Fetch();
                std::ostringstream line;
                line << "BLR^N^" << id << '^' << Clean(fields[0].GetString()) << '^' << Clean(fields[1].GetString());
                handler->SendSysMessage(line.str().c_str());
            } while (result->NextRow());
        }

        std::ostringstream end;
        end << "BLR^F^" << id;
        handler->SendSysMessage(end.str().c_str());
        return true;
    }

    // .issue add #quest^text: a bug report; position, zone and target of the reporter are stored with it
    static bool HandleIssueAdd(ChatHandler* handler, char const* args)
    {
        std::string input = args ? args : "";
        size_t separator = input.find('^');
        if (separator == std::string::npos)
            return false;

        uint32 quest = uint32(atoi(input.substr(0, separator).c_str()));
        std::string text = Trim(Clean(input.substr(separator + 1)));
        if (text.empty())
            return false;
        if (text.size() > REPORT_TEXT_MAX)
        {
            handler->SendSysMessage("BLR^X^long");
            return true;
        }

        StoreReport(handler, true, "", quest, ValidUtf8(text));
        handler->SendSysMessage("BLR^A");
        return true;
    }

    // .bugmore <part>: one part of a long report or answer, kept until the .bugreport or .bugreply that
    // follows. Without a part it only answers. Answers BLR^O^<characters kept>^<maximum>, BLR^X^long when it is full.
    static bool HandleBugMore(ChatHandler* handler, char const* args)
    {
        WorldSession* session = handler->GetSession();
        if (!session)
            return false;
        std::string part = Trim(Clean(args ? args : ""));
        uint32 account = session->GetAccountId();
        time_t now = time(nullptr);
        auto it = moreParts.find(account);
        if (it != moreParts.end() && now - it->second.last > MORE_KEEP_SECONDS)
        {
            moreParts.erase(it);
            it = moreParts.end();
        }
        size_t kept = it == moreParts.end() ? 0 : it->second.text.size();
        if (!part.empty())
        {
            if (it == moreParts.end() && moreParts.size() >= MORE_MAX_ACCOUNTS)
                MakeRoom(now);
            PendingText& pending = moreParts[account];
            pending.last = now;
            if (pending.overflow || pending.parts >= MORE_MAX_PARTS || part.size() > REPORT_TEXT_MAX || kept + 1 + part.size() > REPORT_LONG_MAX)
            {
                pending.overflow = true;
                handler->SendSysMessage("BLR^X^long");
                return true;
            }
            pending.text = Join(pending.text, part);
            ++pending.parts;
            kept = pending.text.size();
        }
        std::ostringstream answer;
        answer << "BLR^O^" << kept << "^" << REPORT_LONG_MAX;
        handler->SendSysMessage(answer.str().c_str());
        return true;
    }

    // .bugreport #place^category^#quest^text: the report for every player. place 1 = send my position, zone and
    // target along, 0 = leave them out (a remark on an older report, or not at the spot where it happens).
    // Answers BLR^A, BLR^X^long, or BLR^X^wait^seconds / BLR^X^limit when a player account reports too often.
    static bool HandleBugReport(ChatHandler* handler, char const* args)
    {
        std::string input = args ? args : "";
        size_t first = input.find('^');
        size_t second = first == std::string::npos ? first : input.find('^', first + 1);
        size_t third = second == std::string::npos ? second : input.find('^', second + 1);
        if (third == std::string::npos)
        {
            DropMore(handler);
            return false;
        }

        bool withPlace = atoi(input.substr(0, first).c_str()) != 0;
        std::string category = Trim(Clean(input.substr(first + 1, second - first - 1)));
        uint32 quest = uint32(atoi(input.substr(second + 1, third - second - 1).c_str()));
        std::string text = Trim(Clean(input.substr(third + 1)));
        if (text.empty())
        {
            DropMore(handler);
            return false;
        }
        bool tooLong = text.size() > REPORT_TEXT_MAX;
        text = ValidUtf8(TakeMore(handler, text, tooLong));
        if (tooLong || text.size() > REPORT_LONG_MAX)
        {
            handler->SendSysMessage("BLR^X^long");
            return true;
        }
        category = ValidUtf8(category);
        utf8truncate(category, REPORT_CATEGORY_MAX);

        // game masters and the console report as often as they like
        WorldSession* session = handler->GetSession();
        if (session && !session->HasPermission(RBAC_PERM_COMMAND_ISSUE))
        {
            if (Refused(handler, recentReports, session->GetAccountId(), REPORT_PAUSE_SECONDS))
                return true;
            Count(recentReports, session->GetAccountId());
        }

        StoreReport(handler, withPlace, category, quest, text);
        handler->SendSysMessage("BLR^A");
        return true;
    }

    // .bugmine: the open points of this account (reported by it, or with a question for it), newest first.
    // BLR^Y, a BLR^M^id^pct^asked^title^question line per point, BLR^Z^count. asked 1 = the question is for you.
    // From the console: .bugmine #account
    static bool HandleBugMine(ChatHandler* handler, char const* args)
    {
        WorldSession* session = handler->GetSession();
        uint32 account = session ? session->GetAccountId() : uint32(args ? atoi(args) : 0);

        // no answer at all when asked again at once: the addon keeps the list it has
        if (session && !session->HasPermission(RBAC_PERM_COMMAND_ISSUE) && !MayQuery(lastMine, account, MINE_PAUSE_SECONDS))
            return true;

        handler->SendSysMessage("BLR^Y");

        uint32 count = 0;
        if (account)
        {
            if (QueryResult result = CharacterDatabase.PQuery("SELECT id, pct, ask_account, title, question FROM todo_issues "
                "WHERE account = %u OR ask_account = %u ORDER BY id DESC LIMIT %u", account, account, MINE_LIMIT))
            {
                do
                {
                    Field* fields = result->Fetch();
                    bool asked = fields[2].GetUInt32() == account;
                    std::ostringstream line;
                    line << "BLR^M^" << fields[0].GetUInt32() << '^' << uint32(fields[1].GetUInt8()) << '^' << (asked ? 1 : 0)
                         << '^' << Clean(fields[3].GetString()) << '^' << (asked ? Clean(fields[4].GetString()) : std::string());
                    handler->SendSysMessage(line.str().c_str());
                    ++count;
                } while (result->NextRow());
            }
        }

        std::ostringstream end;
        end << "BLR^Z^" << count;
        handler->SendSysMessage(end.str().c_str());
        return true;
    }

    // .bugreply #id^text: a note on a point. A player only on a point he reported or was asked about.
    // Answers BLR^R^id, or BLR^X^unknown / notyours / long / limit / wait^seconds.
    static bool HandleBugReply(ChatHandler* handler, char const* args)
    {
        std::string input = args ? args : "";
        size_t separator = input.find('^');
        if (separator == std::string::npos)
        {
            DropMore(handler);
            return false;
        }

        uint32 id = uint32(atoi(input.substr(0, separator).c_str()));
        std::string text = Trim(Clean(input.substr(separator + 1)));
        if (!id || text.empty())
        {
            DropMore(handler);
            return false;
        }
        bool tooLong = text.size() > REPORT_TEXT_MAX;
        text = ValidUtf8(TakeMore(handler, text, tooLong));
        if (tooLong || text.size() > REPORT_LONG_MAX)
        {
            handler->SendSysMessage("BLR^X^long");
            return true;
        }

        WorldSession* session = handler->GetSession();
        bool limited = session && !session->HasPermission(RBAC_PERM_COMMAND_ISSUE);
        if (limited)
        {
            if (Refused(handler, recentReplies, session->GetAccountId(), REPLY_PAUSE_SECONDS))
                return true;
            // an unknown or foreign point is not counted as a reply, but still cost a query
            if (!MayQuery(lastReplyQuery, session->GetAccountId(), QUERY_PAUSE_SECONDS))
            {
                std::ostringstream wait;
                wait << "BLR^X^wait^" << QUERY_PAUSE_SECONDS;
                handler->SendSysMessage(wait.str().c_str());
                return true;
            }
        }

        QueryResult issue = CharacterDatabase.PQuery("SELECT account, ask_account FROM todo_issues WHERE id = %u", id);
        if (!issue)
        {
            handler->SendSysMessage("BLR^X^unknown");
            return true;
        }

        uint32 account = 0;
        std::string name = "console";
        if (session)
        {
            account = session->GetAccountId();
            name = session->GetPlayer()->GetName();
            if (limited)
            {
                Field* fields = issue->Fetch();
                if (fields[0].GetUInt32() != account && fields[1].GetUInt32() != account)
                {
                    handler->SendSysMessage("BLR^X^notyours");
                    return true;
                }

                Count(recentReplies, account);
            }
        }

        CharacterDatabase.EscapeString(name);
        CharacterDatabase.EscapeString(text);
        CharacterDatabase.PExecute("INSERT INTO todo_replies (issue, account, name, text) VALUES (%u, %u, '%s', '%s')", id, account, name.c_str(), text.c_str());

        std::ostringstream done;
        done << "BLR^R^" << id;
        handler->SendSysMessage(done.str().c_str());
        return true;
    }
};

class botlife_report_report_limits : public WorldScript
{
public:
    botlife_report_report_limits() : WorldScript("botlife_report_report_limits") { }

    void OnStartup() override
    {
        LoadRecent(recentReports, "todo_reports");
        LoadRecent(recentReplies, "todo_replies");
    }
};

void AddSC_mod_botlife_report()
{
    new botlife_report_report_limits();
    new botlife_report_issue_commandscript();
}
