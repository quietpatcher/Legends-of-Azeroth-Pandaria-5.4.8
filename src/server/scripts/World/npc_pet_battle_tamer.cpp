/*
* This file is part of the Pandaria 5.4.8 Project. See THANKS file for Copyright information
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

// Pet tamer NPCs: the pet battle against the fixed team of the tamer (world table battle_pet_npc_team).
// The client has no request opcode for a tamer: the battle starts from a gossip option, which is only offered while the
// player has a quest with an open "Defeat <tamer>" objective (QUEST_OBJECTIVE_WINPETBATTLEAGAINSTNPC) for this tamer.

#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "Creature.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "PetBattle.h"
#include "Player.h"
#include "QuestDef.h"
#include "World.h"
#include "WorldSession.h"

enum PetBattleTamer
{
    BROADCAST_TEXT_TAMER_FIGHT  = 62660,                        // "Think you can take me in a pet battle?  Let's fight!"
    GOSSIP_ACTION_TAMER_FIGHT   = GOSSIP_ACTION_INFO_DEF + 660,
};

// distance between the two teams, on the line in front of the tamer
static float const TAMER_BATTLE_DISTANCE = 10.0f;

class npc_pet_battle_tamer : public CreatureScript
{
public:
    npc_pet_battle_tamer() : CreatureScript("npc_pet_battle_tamer") { }

    // the player has a quest in the log with an objective to defeat this tamer that is not done yet
    static bool HasOpenTamerObjective(Player* player, uint32 tamerEntry)
    {
        for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            uint32 questId = player->GetQuestSlotQuestId(slot);
            if (!questId || player->GetQuestStatus(questId) != QUEST_STATUS_INCOMPLETE)
                continue;

            Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
            if (!quest)
                continue;

            for (auto const& objective : quest->Objectives)
                if (objective.Type == QUEST_OBJECTIVE_WINPETBATTLEAGAINSTNPC
                    && objective.ObjectID == int32(tamerEntry)
                    && player->GetQuestObjectiveCounter(objective.ID) < uint32(objective.Amount))
                    return true;
        }

        return false;
    }

    static bool CanOfferBattle(Player* player, Creature* creature)
    {
        return sWorld->getBoolConfig(CONFIG_PET_BATTLES_ENABLED)
            && sObjectMgr->GetBattlePetNpcTeam(creature->GetEntry())
            && HasOpenTamerObjective(player, creature->GetEntry());
    }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        // the regular gossip menu of the creature with its quests, plus the battle option
        player->PrepareGossipMenu(creature, creature->GetGossipMenuId(), true);

        if (CanOfferBattle(player, creature))
        {
            std::string text = "Think you can take me in a pet battle?  Let's fight!";
            if (BroadcastText const* broadcastText = sObjectMgr->GetBroadcastText(BROADCAST_TEXT_TAMER_FIGHT))
                text = broadcastText->GetText(player->GetSession()->GetSessionDbLocaleIndex(), creature->GetGender());

            AddGossipItemFor(player, GOSSIP_ICON_CHAT, text, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_TAMER_FIGHT);
        }

        player->SendPreparedGossip(creature);
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
    {
        // every other option belongs to the gossip menu of the creature
        if (action != GOSSIP_ACTION_TAMER_FIGHT)
            return false;

        CloseGossipMenuFor(player);

        // never trust the client: the option may come from an old menu
        if (!CanOfferBattle(player, creature))
            return true;

        uint8 reason = PET_BATTLE_REQUEST_FAILED;
        if (!sPetBattleSystem->CanStartBattle(player, reason))
        {
            TC_LOG_INFO("server.battlepets", "Tamer battle: player {} ({}) cannot start a battle against tamer {}: reason {}",
                player->GetName(), player->GetGUID().GetCounter(), creature->GetEntry(), reason);

            player->GetSession()->SendPetBattleRequestFailed(reason);
            return true;
        }

        StartBattle(player, creature);
        return true;
    }

private:
    // The teams stand on a line in front of the tamer: the tamer's team at the tamer, the player's team 10 yards in front of him.
    // When that spot is not reachable in a straight line (wall, cliff) the player's own position is used, so the battle always starts.
    static void StartBattle(Player* player, Creature* creature)
    {
        Map* map = creature->GetMap();

        G3D::Vector3 tamerPos(creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ());

        float o = creature->GetOrientation();
        G3D::Vector3 playerTeamPos(tamerPos.x + TAMER_BATTLE_DISTANCE * std::cos(o), tamerPos.y + TAMER_BATTLE_DISTANCE * std::sin(o), tamerPos.z);

        bool inFront = true;
        float ground = map->GetHeight(creature->GetPhaseMask(), playerTeamPos.x, playerTeamPos.y, tamerPos.z + 2.0f);
        if (ground <= INVALID_HEIGHT || std::fabs(ground - tamerPos.z) > 5.0f)
            inFront = false;
        else
        {
            playerTeamPos.z = ground;

            float hitX, hitY, hitZ;
            if (map->getObjectHitPos(creature->GetPhaseMask(), tamerPos.x, tamerPos.y, tamerPos.z + 1.0f, playerTeamPos.x, playerTeamPos.y, playerTeamPos.z + 1.0f, hitX, hitY, hitZ, 0.0f))
                inFront = false;
        }

        if (!inFront)
            playerTeamPos = G3D::Vector3(player->GetPositionX(), player->GetPositionY(), player->GetPositionZ());

        PetBattleRequest request;
        request.OpponentGuid = creature->GetGUID();
        request.TeamPositions[PET_BATTLE_TEAM_CHALLANGER] = playerTeamPos;
        request.TeamPositions[PET_BATTLE_TEAM_OPPONENT] = tamerPos;
        request.BattleOrigin = (playerTeamPos + tamerPos) / 2.0f;
        request.BattleFacing = creature->GetAngle(playerTeamPos.x, playerTeamPos.y);
        request.LocationResult = 0;
        request.Type = PET_BATTLE_TYPE_PVE;
        request.Challenger = player;
        request.Opponent = creature;
        request.TamerEntry = creature->GetEntry();

        // setup player, as for a wild battle; the tamer stays as he is and can fight several players at once
        player->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PACIFIED | UNIT_FLAG_IMMUNE_TO_NPC);
        player->SetTarget(creature->GetGUID());
        player->SetFacingTo(player->GetAngle(tamerPos.x, tamerPos.y));
        player->SetControlled(true, UNIT_STATE_ROOT);

        TC_LOG_INFO("server.battlepets", "Tamer battle: player {} ({}) starts against tamer {} (guid {}), team of {} pets, player team at {:.1f} {:.1f} {:.1f} ({}), tamer at {:.1f} {:.1f} {:.1f}, facing {:.2f}",
            player->GetName(), player->GetGUID().GetCounter(), creature->GetEntry(), creature->GetGUID().GetCounter(),
            sObjectMgr->GetBattlePetNpcTeam(creature->GetEntry())->size(),
            playerTeamPos.x, playerTeamPos.y, playerTeamPos.z, inFront ? "in front of the tamer" : "player position",
            tamerPos.x, tamerPos.y, tamerPos.z, request.BattleFacing);

        sPetBattleSystem->Create(request);
    }
};

void AddSC_npc_pet_battle_tamer()
{
    new npc_pet_battle_tamer();
}
