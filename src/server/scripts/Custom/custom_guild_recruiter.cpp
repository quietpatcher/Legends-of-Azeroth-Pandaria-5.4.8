/*
 * Guild recruiters (to-do 248)
 *
 * The recruiters 990014 (Alliance) and 990015 (Horde) stand in the starting zones and give one quest each
 * (99104 and 99105). Handing it in adds the player to the faction guild: Lions of Northshire (2) or Darkspear
 * Tidecallers (11), at the lowest rank. Players who already have a guild and bots are left alone.
 */

#include "ScriptMgr.h"
#include "Player.h"
#include "WorldSession.h"
#include "Guild.h"
#include "GuildMgr.h"

enum GuildRecruiter
{
    QUEST_JOIN_ALLIANCE_GUILD = 99104,
    QUEST_JOIN_HORDE_GUILD    = 99105,
    GUILD_ID_ALLIANCE         = 2,
    GUILD_ID_HORDE            = 11
};

class custom_guild_recruiter : public PlayerScript
{
public:
    custom_guild_recruiter() : PlayerScript("custom_guild_recruiter") { }

    void OnQuestRewarded(Player* player, const Quest* quest)
    {
        if (!player || !quest)
            return;

        uint32 guildId;
        switch (quest->GetQuestId())
        {
            case QUEST_JOIN_ALLIANCE_GUILD: guildId = GUILD_ID_ALLIANCE; break;
            case QUEST_JOIN_HORDE_GUILD:    guildId = GUILD_ID_HORDE;    break;
            default: return;
        }

        if (!player->GetSession() || player->GetSession()->IsBot() || player->GetGuildId())
            return;

        if (Guild* guild = sGuildMgr->GetGuildById(guildId))
            guild->AddMember(player->GetGUID());
    }
};

void AddSC_custom_guild_recruiter()
{
    new custom_guild_recruiter();
}
