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
 * BotLife: walking with the movement of the playerbots engine (MoveFarTo of NewRpg).
 *
 * MoveFarTo is a protected member of NewRpgBaseAction, so the module has an action of its own that opens it. No change to
 * the playerbots core is needed. MoveFarTo brings what the walking of BotLife itself does not: its stuck recovery, and for a
 * destination on another map (or after 30 s without progress) the travel graph with boats, zeppelins, elevators, flight
 * paths and portals (RoamTransport).
 * only used when BotLife.UseMoveFarTo is on; the path walking of BotLife stays as it was otherwise.
 */

#include "BotLife.h"
#include "BotLifeCompat.h"
#include "NewRpgBaseAction.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "WorldPosition.h"

class BotLifeMover : public NewRpgBaseAction
{
public:
    explicit BotLifeMover(PlayerbotAI* botAI) : NewRpgBaseAction(botAI, "botlife move") {}
    bool Go(WorldPosition const& dest) { return MoveFarTo(dest); }
    bool Execute(Event /*event*/) override { return false; }
};

bool BotLifeMgr::MoveFar(Player* bot, BotLifeInfo& t, uint32 map, float x, float y, float z)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI)
        return false;
    // the AI object is made again on a full reset: the action must follow it
    if (!t.mover || t.moverAI != botAI)
    {
        t.mover = std::make_shared<BotLifeMover>(botAI);
        t.moverAI = botAI;
    }
    return t.mover->Go(WorldPosition(map, x, y, z));
}
