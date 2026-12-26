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
 * BotLife module: script hooks and the '.botlife' command.
 *
 * The module hangs on the playerbots module at one point only: PlayerbotAI::PreUpdateHook, called for every bot before the
 * engine runs. Everything else comes through the script hooks of the core.
 */

#include "BotLife.h"
#include "Chat.h"
#include "Creature.h"
#include "ChatCommand.h"
#include "Guild.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RandomPlayerbotMgr.h"
#include "Playerbots.h"
#include "QuestDef.h"
#include "RBAC.h"
#include "ScriptMgr.h"
#include "WorldSession.h"
#include <sstream>

namespace
{
    bool BotLifePreUpdate(PlayerbotAI* botAI, uint32 elapsed, bool minimal)
    {
        bool const steered = !minimal && sBotLife->UpdateBot(botAI, elapsed);
        sBotLife->QuestTrace(botAI, minimal, steered);
        sBotLife->QuestStatTick(botAI->GetBot());
        return steered;
    }
}

namespace
{
    // the bots of the quest engine: on passive ticks (10 s apart) they neither run back to their corpse nor follow up a fight
    bool BotLifeForceActive(PlayerbotAI* botAI)
    {
        return botAI->GetBot() && sBotLife->QuestBand(botAI->GetBot()) && sRandomPlayerbotMgr->IsRandomBot(botAI->GetBot());
    }
}

extern bool (*RandomBotKeepGroupHook)(Player* bot);   // Manager/RandomPlayerbotMgr.cpp of the playerbots module
// strategy/RPG/NewRpgRoamTransport.cpp of the playerbots module
namespace RoamTransport
{
    extern bool (*HoldTeleportHook)(Player* bot);
}

namespace
{
    bool BotLifeHoldTeleport(Player* bot)
    {
        return sBotLife->HoldsTeleport(bot);
    }

    // a party BotLife formed
    bool BotLifeKeepGroup(Player* bot)
    {
        return sBotLife->Info(bot).party != BOTLIFE_PARTY_NONE;
    }
}

class BotLifePlayerScript : public PlayerScript
{
public:
    BotLifePlayerScript() : PlayerScript("BotLifePlayerScript") { }

    void OnCreatureKill(Player* killer, Creature* killed) override
    {
        sBotLife->QuestStat(killer, "kill", killed ? killed->GetEntry() : 0);
        sBotLife->OnCreatureKill(killer, killed);
    }

    void OnPlayerKilledByCreature(Creature* killer, Player* killed) override
    {
        sBotLife->OnKilledByCreature(killer, killed);
    }

    void OnPVPKill(Player* killer, Player* killed) override
    {
        sBotLife->OnKilledByPlayer(killer, killed);
    }

    void OnLevelChanged(Player* player, uint8 oldLevel) override
    {
        sBotLife->OnLevelChanged(player, oldLevel);
    }

    void OnQuestRewarded(Player* player, Quest const* quest) override
    {
        sBotLife->QuestStat(player, "quest", quest ? quest->GetQuestId() : 0);
        sBotLife->OnQuestRewarded(player, quest);
    }

    void OnLogin(Player* player) override
    {
        if (!player || !player->GetSession())
            return;
        if (!player->GetSession()->IsBot())
            sBotLife->OnRealPlayerLogin(player);
        else
            sBotLife->Info(player) = BotLifeInfo();   // a bot that logs in starts with a clean state, as a new PlayerbotAI does
    }

    void OnLogout(Player* player) override
    {
        // The state of a bot is kept (not erased) at logout: its own thread may still be in UpdateBot.
        if (player && player->GetSession() && !player->GetSession()->IsBot())
            sBotLife->OnRealPlayerLogout(player);
    }

    void OnChat(Player* player, uint32 /*type*/, uint32 /*lang*/, std::string& msg, Guild* guild) override
    {
        if (player && guild && player->GetSession() && !player->GetSession()->IsBot())
            sBotLife->OnGuildChat(player, msg, guild);
    }
};

class BotLifeWorldScript : public WorldScript
{
public:
    BotLifeWorldScript() : WorldScript("BotLifeWorldScript") { }

    void OnStartup() override
    {
        sBotLife->LoadCaches();
        PlayerbotAI::PreUpdateHook = &BotLifePreUpdate;
        PlayerbotAI::ForceActiveHook = &BotLifeForceActive;
        RoamTransport::HoldTeleportHook = &BotLifeHoldTeleport;
        RandomBotKeepGroupHook = &BotLifeKeepGroup;
    }

    void OnUpdate(uint32 diff) override
    {
        sBotLife->WorldUpdate(diff);
    }
};

// .botlife guilds | taxi status | taxi nodes <bot> | taxi go <bot> <x> <y> <z> | ferry status | ferry go <bot> <map>
class botlife_commandscript : public CommandScript
{
public:
    botlife_commandscript() : CommandScript("botlife_commandscript") { }

    std::vector<ChatCommand> GetCommands() const override
    {
        static std::vector<ChatCommand> commandTable =
        {
            { "botlife", &HandleBotLifeCommand, rbac::RBAC_PERM_COMMAND_PMON, Trinity::ChatCommands::Console::Yes },
        };
        return commandTable;
    }

    static bool HandleBotLifeCommand(ChatHandler* handler, char const* args)
    {
        std::istringstream in(args ? args : "");
        std::string what, sub, name;
        in >> what >> sub;
        std::string result;
        if (what == "guilds")
        {
            sBotLife->PrintGuilds(handler);
            return true;
        }
        if (what == "taxi" && sub == "status")
            result = sBotLife->TaxiStatus();
        else if (what == "taxi" && sub == "nodes" && (in >> name))
            result = sBotLife->TaxiNodes(name);
        else if (what == "taxi" && sub == "go")
        {
            float x = 0.0f, y = 0.0f, z = 0.0f;
            if (in >> name >> x >> y >> z)
                result = sBotLife->TaxiTest(name, x, y, z);
        }
        else if (what == "ferry" && sub == "status")
            result = sBotLife->FerryStatus();
        else if (what == "ferry" && sub == "go")
        {
            uint32 map = 0;
            if (in >> name >> map)
                result = sBotLife->FerryTest(name, map);
        }
        if (result.empty())
            result = "usage: .botlife guilds | taxi status | taxi nodes <bot> | taxi go <bot> <x> <y> <z> | ferry status | ferry go <bot> <map>";
        handler->SendSysMessage(result.c_str());
        return true;
    }
};

void AddSC_mod_botlife()
{
    new BotLifePlayerScript();
    new BotLifeWorldScript();
    new botlife_commandscript();
}
